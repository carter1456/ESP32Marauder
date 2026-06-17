#ifndef FS_H_MOCK
#define FS_H_MOCK

#include "Arduino.h"
#include <vector>

namespace fs {

class File {
public:
    bool valid = false;
    std::vector<uint8_t> written_data;

    operator bool() const { return valid; }
    void close() { valid = false; }
    size_t write(const uint8_t* buf, size_t len) {
        for (size_t i = 0; i < len; i++) written_data.push_back(buf[i]);
        return len;
    }
};

class FS {
public:
    bool file_exists = false;

    bool exists(const String&) { return file_exists; }
    File open(const String&, const char* mode = "r") {
        File f;
        f.valid = true;
        return f;
    }
};

} // namespace fs

using File = fs::File;

#endif // FS_H_MOCK
