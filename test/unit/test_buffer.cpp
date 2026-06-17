/**
 * Unit tests for Buffer module logic.
 *
 * Tests the pcap header serialization, double-buffer switching,
 * and packet dropping behavior extracted from
 * esp32_marauder/Buffer.cpp.
 */
#include <gtest/gtest.h>
#include "Arduino.h"
#include "FS.h"

#define BUF_SIZE 3 * 1024
#define SNAP_LEN 2324

/**
 * Standalone Buffer reimplementation for native testing.
 * Mirrors esp32_marauder/Buffer.cpp exactly, but replaces
 * SD/SPIFFS file I/O with in-memory vectors.
 */
class TestableBuffer {
public:
    uint8_t* bufA;
    uint8_t* bufB;

    uint32_t bufSizeA = 0;
    uint32_t bufSizeB = 0;

    bool writing = false;
    bool useA = true;
    bool saving = false;

    // Collect all bytes written during open() for pcap header verification
    std::vector<uint8_t> header_bytes;
    bool capture_header = false;

    TestableBuffer() {
        bufA = (uint8_t*)malloc(BUF_SIZE);
        bufB = (uint8_t*)malloc(BUF_SIZE);
        memset(bufA, 0, BUF_SIZE);
        memset(bufB, 0, BUF_SIZE);
    }

    ~TestableBuffer() {
        free(bufA);
        free(bufB);
    }

    void open() {
        bufSizeA = 0;
        bufSizeB = 0;
        writing = true;
        capture_header = true;
        header_bytes.clear();

        write(uint32_t(0xa1b2c3d4)); // magic number
        write(uint16_t(2));           // major version
        write(uint16_t(4));           // minor version
        write(int32_t(0));            // GMT correction
        write(uint32_t(0));           // timestamp accuracy
        write(uint32_t(SNAP_LEN));    // max packet length
        write(uint32_t(105));         // data link type

        capture_header = false;
    }

    void addPacket(uint8_t* buf, uint32_t len) {
        if ((useA && bufSizeA + len >= BUF_SIZE && bufSizeB > 0) ||
            (!useA && bufSizeB + len >= BUF_SIZE && bufSizeA > 0)) {
            return;
        }

        if (useA && bufSizeA + len + 16 >= BUF_SIZE && bufSizeB == 0) {
            useA = false;
        } else if (!useA && bufSizeB + len + 16 >= BUF_SIZE && bufSizeA == 0) {
            useA = true;
        }

        uint32_t microSeconds = micros();
        uint32_t seconds = (microSeconds / 1000) / 1000;
        microSeconds -= seconds * 1000 * 1000;

        write(seconds);
        write(microSeconds);
        write(len);
        write(len);
        write(buf, len);
    }

    void write(int32_t n) {
        uint8_t buf[4];
        buf[0] = n;
        buf[1] = n >> 8;
        buf[2] = n >> 16;
        buf[3] = n >> 24;
        write(buf, 4);
    }

    void write(uint32_t n) {
        uint8_t buf[4];
        buf[0] = n;
        buf[1] = n >> 8;
        buf[2] = n >> 16;
        buf[3] = n >> 24;
        write(buf, 4);
    }

    void write(uint16_t n) {
        uint8_t buf[2];
        buf[0] = n;
        buf[1] = n >> 8;
        write(buf, 2);
    }

    void write(uint8_t* buf, uint32_t len) {
        if (!writing) return;

        if (capture_header) {
            for (uint32_t i = 0; i < len; i++)
                header_bytes.push_back(buf[i]);
        }

        if (useA) {
            memcpy(&bufA[bufSizeA], buf, len);
            bufSizeA += len;
        } else {
            memcpy(&bufB[bufSizeB], buf, len);
            bufSizeB += len;
        }
    }

    // Simulate save (drains the non-active buffer)
    std::vector<uint8_t> simulateSave() {
        std::vector<uint8_t> saved;
        if (saving) return saved;
        if ((useA && bufSizeB == 0) || (!useA && bufSizeA == 0))
            return saved;

        saving = true;
        if (useA) {
            saved.assign(bufB, bufB + bufSizeB);
            bufSizeB = 0;
        } else {
            saved.assign(bufA, bufA + bufSizeA);
            bufSizeA = 0;
        }
        saving = false;
        return saved;
    }

    // Simulate forceSave (drains both buffers)
    std::vector<uint8_t> simulateForceSave() {
        std::vector<uint8_t> saved;
        uint32_t len = bufSizeA + bufSizeB;
        if (len == 0) return saved;

        saving = true;
        writing = false;

        if (useA) {
            if (bufSizeB > 0) {
                saved.insert(saved.end(), bufB, bufB + bufSizeB);
                bufSizeB = 0;
            }
            if (bufSizeA > 0) {
                saved.insert(saved.end(), bufA, bufA + bufSizeA);
                bufSizeA = 0;
            }
        } else {
            if (bufSizeA > 0) {
                saved.insert(saved.end(), bufA, bufA + bufSizeA);
                bufSizeA = 0;
            }
            if (bufSizeB > 0) {
                saved.insert(saved.end(), bufB, bufB + bufSizeB);
                bufSizeB = 0;
            }
        }

        saving = false;
        writing = true;
        return saved;
    }
};

// Helper: read a little-endian uint32 from a byte vector
static uint32_t readLE32(const std::vector<uint8_t>& v, size_t offset) {
    return v[offset] | (v[offset+1] << 8) | (v[offset+2] << 16) | (v[offset+3] << 24);
}

static uint16_t readLE16(const std::vector<uint8_t>& v, size_t offset) {
    return v[offset] | (v[offset+1] << 8);
}

// ---- pcap header tests ----

class BufferPcapHeaderTest : public ::testing::Test {
protected:
    TestableBuffer buf;
    void SetUp() override { buf.open(); }
};

TEST_F(BufferPcapHeaderTest, HeaderIs24Bytes) {
    EXPECT_EQ(buf.header_bytes.size(), 24u);
}

TEST_F(BufferPcapHeaderTest, MagicNumber) {
    EXPECT_EQ(readLE32(buf.header_bytes, 0), 0xa1b2c3d4u);
}

TEST_F(BufferPcapHeaderTest, VersionNumbers) {
    EXPECT_EQ(readLE16(buf.header_bytes, 4), 2u); // major
    EXPECT_EQ(readLE16(buf.header_bytes, 6), 4u); // minor
}

TEST_F(BufferPcapHeaderTest, TimezoneAndAccuracy) {
    EXPECT_EQ(readLE32(buf.header_bytes, 8), 0u);  // GMT correction
    EXPECT_EQ(readLE32(buf.header_bytes, 12), 0u); // accuracy
}

TEST_F(BufferPcapHeaderTest, SnapLen) {
    EXPECT_EQ(readLE32(buf.header_bytes, 16), SNAP_LEN);
}

TEST_F(BufferPcapHeaderTest, DataLinkType) {
    EXPECT_EQ(readLE32(buf.header_bytes, 20), 105u); // 802.11
}

// ---- Double-buffer switching tests ----

class BufferSwitchingTest : public ::testing::Test {
protected:
    TestableBuffer buf;
    void SetUp() override { buf.open(); }
};

TEST_F(BufferSwitchingTest, StartsWithBufferA) {
    EXPECT_TRUE(buf.useA);
}

TEST_F(BufferSwitchingTest, SmallPacketStaysInA) {
    uint8_t data[10] = {1,2,3,4,5,6,7,8,9,10};
    mock_micros_val = 1000000; // 1 second
    buf.addPacket(data, 10);
    EXPECT_TRUE(buf.useA);
    // Header (24) + packet header (16) + data (10)
    EXPECT_EQ(buf.bufSizeA, 24u + 16u + 10u);
    EXPECT_EQ(buf.bufSizeB, 0u);
}

TEST_F(BufferSwitchingTest, SwitchesToBWhenAFull) {
    // Fill buffer A close to BUF_SIZE
    // Header is 24 bytes. We need bufSizeA + len + 16 >= BUF_SIZE to trigger switch.
    // BUF_SIZE = 3072. After header: 24 bytes used. Need to fill to ~3072 - 16.
    uint8_t data[256];
    memset(data, 0xAA, 256);
    mock_micros_val = 2000000;

    // Each packet adds 16 (pcap record header) + 256 (data) = 272 bytes
    // After header: 24 bytes. Remaining: 3072 - 24 = 3048
    // 3048 / 272 = 11.2, so 11 packets fit. 12th should trigger switch.
    for (int i = 0; i < 11; i++) {
        buf.addPacket(data, 256);
    }
    EXPECT_TRUE(buf.useA);

    // This packet should cause the switch to B
    buf.addPacket(data, 256);
    EXPECT_FALSE(buf.useA);
    EXPECT_GT(buf.bufSizeB, 0u);
}

TEST_F(BufferSwitchingTest, DropsPacketWhenBothFull) {
    uint8_t data[256];
    memset(data, 0xBB, 256);
    mock_micros_val = 3000000;

    // Fill buffer A
    for (int i = 0; i < 11; i++) {
        buf.addPacket(data, 256);
    }
    // Switch to B
    buf.addPacket(data, 256);
    EXPECT_FALSE(buf.useA);

    // Fill buffer B
    for (int i = 0; i < 10; i++) {
        buf.addPacket(data, 256);
    }

    uint32_t prevSizeA = buf.bufSizeA;
    uint32_t prevSizeB = buf.bufSizeB;

    // This should be dropped since both buffers are nearly full
    buf.addPacket(data, 256);

    // Sizes should not have grown (packet was dropped)
    EXPECT_EQ(buf.bufSizeA, prevSizeA);
    EXPECT_EQ(buf.bufSizeB, prevSizeB);
}

// ---- Packet timestamp tests ----

class BufferTimestampTest : public ::testing::Test {
protected:
    TestableBuffer buf;
};

TEST_F(BufferTimestampTest, TimestampDecomposition) {
    buf.open();
    uint32_t headerSize = buf.bufSizeA;

    mock_micros_val = 45200400; // 45s, 200400us
    uint8_t data[4] = {0xDE, 0xAD, 0xBE, 0xEF};
    buf.addPacket(data, 4);

    // Packet record starts at headerSize in bufA
    // Record: ts_sec(4) ts_usec(4) incl_len(4) orig_len(4) payload(4)
    uint8_t* rec = buf.bufA + headerSize;

    uint32_t ts_sec = rec[0] | (rec[1] << 8) | (rec[2] << 16) | (rec[3] << 24);
    uint32_t ts_usec = rec[4] | (rec[5] << 8) | (rec[6] << 16) | (rec[7] << 24);
    uint32_t incl_len = rec[8] | (rec[9] << 8) | (rec[10] << 16) | (rec[11] << 24);
    uint32_t orig_len = rec[12] | (rec[13] << 8) | (rec[14] << 16) | (rec[15] << 24);

    EXPECT_EQ(ts_sec, 45u);
    EXPECT_EQ(ts_usec, 200400u);
    EXPECT_EQ(incl_len, 4u);
    EXPECT_EQ(orig_len, 4u);

    // Verify payload
    EXPECT_EQ(rec[16], 0xDE);
    EXPECT_EQ(rec[17], 0xAD);
    EXPECT_EQ(rec[18], 0xBE);
    EXPECT_EQ(rec[19], 0xEF);
}

TEST_F(BufferTimestampTest, ZeroMicros) {
    buf.open();
    uint32_t headerSize = buf.bufSizeA;

    mock_micros_val = 0;
    uint8_t data[1] = {0xFF};
    buf.addPacket(data, 1);

    uint8_t* rec = buf.bufA + headerSize;
    uint32_t ts_sec = rec[0] | (rec[1] << 8) | (rec[2] << 16) | (rec[3] << 24);
    uint32_t ts_usec = rec[4] | (rec[5] << 8) | (rec[6] << 16) | (rec[7] << 24);

    EXPECT_EQ(ts_sec, 0u);
    EXPECT_EQ(ts_usec, 0u);
}

// ---- Save/ForceSave tests ----

class BufferSaveTest : public ::testing::Test {
protected:
    TestableBuffer buf;
};

TEST_F(BufferSaveTest, SaveDrainsInactiveBuffer) {
    buf.open();

    uint8_t data[256];
    memset(data, 0xCC, 256);
    mock_micros_val = 1000000;

    // Fill A until it switches to B
    for (int i = 0; i < 12; i++) {
        buf.addPacket(data, 256);
    }
    EXPECT_FALSE(buf.useA); // Now using B
    EXPECT_GT(buf.bufSizeA, 0u);

    auto saved = buf.simulateSave();
    EXPECT_GT(saved.size(), 0u);
    EXPECT_EQ(buf.bufSizeA, 0u); // A was drained
}

TEST_F(BufferSaveTest, ForceSaveDrainsBothBuffers) {
    buf.open();

    uint8_t data[100];
    memset(data, 0xDD, 100);
    mock_micros_val = 5000000;

    buf.addPacket(data, 100);
    EXPECT_GT(buf.bufSizeA, 0u);

    auto saved = buf.simulateForceSave();
    EXPECT_GT(saved.size(), 0u);
    EXPECT_EQ(buf.bufSizeA, 0u);
    EXPECT_EQ(buf.bufSizeB, 0u);
}

TEST_F(BufferSaveTest, ForceSaveEmptyBufferReturnsNothing) {
    // Don't open — buffers stay at 0
    auto saved = buf.simulateForceSave();
    EXPECT_EQ(saved.size(), 0u);
}

// ---- Write-when-not-writing tests ----

class BufferWriteGuardTest : public ::testing::Test {
protected:
    TestableBuffer buf;
};

TEST_F(BufferWriteGuardTest, WriteIgnoredWhenNotWriting) {
    // writing is false by default (before open)
    EXPECT_FALSE(buf.writing);

    uint8_t data[4] = {1, 2, 3, 4};
    buf.write(data, 4);

    EXPECT_EQ(buf.bufSizeA, 0u);
    EXPECT_EQ(buf.bufSizeB, 0u);
}
