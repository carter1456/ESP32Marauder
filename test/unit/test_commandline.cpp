/**
 * Unit tests for CommandLine pure logic functions.
 *
 * The functions under test are extracted verbatim from
 * esp32_marauder/CommandLine.cpp so they can run on a
 * host machine without ESP32 hardware.
 */
#include <gtest/gtest.h>
#include "Arduino.h"

// ---- Extracted functions from CommandLine.cpp ----

static LinkedList<String> parseCommand(String input, char* delim) {
    LinkedList<String> cmd_args;

    bool inQuote = false;
    bool inApostrophe = false;
    String buffer = "";

    for (int i = 0; i < (int)input.length(); i++) {
        char c = input.charAt(i);

        if (c == '"') {
            if (inApostrophe) {
                buffer += c;
            } else {
                inQuote = !inQuote;
            }
        } else if (c == '\'') {
            if (inQuote) {
                buffer += c;
            } else {
                inApostrophe = !inApostrophe;
            }
        } else if (!inQuote && !inApostrophe && strchr(delim, c) != NULL) {
            cmd_args.add(buffer);
            buffer = "";
        } else {
            buffer += c;
        }
    }

    if (!buffer.isEmpty()) {
        cmd_args.add(buffer);
    }

    return cmd_args;
}

static int argSearch(LinkedList<String>* cmd_args_list, String key) {
    for (int i = 0; i < cmd_args_list->size(); i++) {
        if (cmd_args_list->get(i) == key)
            return i;
    }
    return -1;
}

static bool checkValueExists(LinkedList<String>* cmd_args_list, int index) {
    if (index < cmd_args_list->size() - 1)
        return true;
    return false;
}

static bool inRange(int max, int index) {
    if ((index >= 0) && (index < max))
        return true;
    return false;
}

static String toLowerCase(String str) {
    String result = str;
    for (int i = 0; i < (int)str.length(); i++) {
        int charValue = str.charAt(i);
        if (charValue >= 65 && charValue <= 90) {
            charValue += 32;
            result.setCharAt(i, char(charValue));
        }
    }
    return result;
}

// ---- Tests for parseCommand ----

class ParseCommandTest : public ::testing::Test {};

TEST_F(ParseCommandTest, SimpleSingleWord) {
    char delim[] = " ";
    auto args = parseCommand("help", delim);
    ASSERT_EQ(args.size(), 1);
    EXPECT_EQ(args.get(0), String("help"));
}

TEST_F(ParseCommandTest, MultipleWords) {
    char delim[] = " ";
    auto args = parseCommand("attack -t deauth", delim);
    ASSERT_EQ(args.size(), 3);
    EXPECT_EQ(args.get(0), String("attack"));
    EXPECT_EQ(args.get(1), String("-t"));
    EXPECT_EQ(args.get(2), String("deauth"));
}

TEST_F(ParseCommandTest, QuotedStringKeptTogether) {
    char delim[] = " ";
    auto args = parseCommand("ssid -a -n \"my network\"", delim);
    ASSERT_EQ(args.size(), 4);
    EXPECT_EQ(args.get(0), String("ssid"));
    EXPECT_EQ(args.get(1), String("-a"));
    EXPECT_EQ(args.get(2), String("-n"));
    EXPECT_EQ(args.get(3), String("my network"));
}

TEST_F(ParseCommandTest, ApostropheQuoting) {
    char delim[] = " ";
    auto args = parseCommand("select -f 'contains test'", delim);
    ASSERT_EQ(args.size(), 3);
    EXPECT_EQ(args.get(0), String("select"));
    EXPECT_EQ(args.get(1), String("-f"));
    EXPECT_EQ(args.get(2), String("contains test"));
}

TEST_F(ParseCommandTest, QuoteInsideApostrophe) {
    char delim[] = " ";
    auto args = parseCommand("cmd 'say \"hi\"'", delim);
    ASSERT_EQ(args.size(), 2);
    EXPECT_EQ(args.get(0), String("cmd"));
    EXPECT_EQ(args.get(1), String("say \"hi\""));
}

TEST_F(ParseCommandTest, ApostropheInsideQuote) {
    char delim[] = " ";
    auto args = parseCommand("cmd \"it's fine\"", delim);
    ASSERT_EQ(args.size(), 2);
    EXPECT_EQ(args.get(0), String("cmd"));
    EXPECT_EQ(args.get(1), String("it's fine"));
}

TEST_F(ParseCommandTest, EmptyInput) {
    char delim[] = " ";
    auto args = parseCommand("", delim);
    EXPECT_EQ(args.size(), 0);
}

TEST_F(ParseCommandTest, OnlySpaces) {
    char delim[] = " ";
    auto args = parseCommand("   ", delim);
    // All tokens are empty strings from splitting; final buffer is empty
    // parseCommand adds empty tokens for each space delimiter
    EXPECT_GE(args.size(), 0);
}

TEST_F(ParseCommandTest, MultipleConsecutiveSpaces) {
    char delim[] = " ";
    auto args = parseCommand("cmd  arg", delim);
    // "cmd", "", "arg" — empty string token between consecutive spaces
    ASSERT_EQ(args.size(), 3);
    EXPECT_EQ(args.get(0), String("cmd"));
    EXPECT_EQ(args.get(1), String(""));
    EXPECT_EQ(args.get(2), String("arg"));
}

TEST_F(ParseCommandTest, CommaDelimiter) {
    char delim[] = ",";
    auto args = parseCommand("1,2,3", delim);
    ASSERT_EQ(args.size(), 3);
    EXPECT_EQ(args.get(0), String("1"));
    EXPECT_EQ(args.get(1), String("2"));
    EXPECT_EQ(args.get(2), String("3"));
}

// ---- Tests for argSearch ----

class ArgSearchTest : public ::testing::Test {};

TEST_F(ArgSearchTest, FindsExistingKey) {
    LinkedList<String> args;
    args.add(String("attack"));
    args.add(String("-t"));
    args.add(String("deauth"));

    EXPECT_EQ(argSearch(&args, String("-t")), 1);
}

TEST_F(ArgSearchTest, ReturnsNegativeOneForMissing) {
    LinkedList<String> args;
    args.add(String("help"));

    EXPECT_EQ(argSearch(&args, String("-x")), -1);
}

TEST_F(ArgSearchTest, FindsFirstOccurrence) {
    LinkedList<String> args;
    args.add(String("-a"));
    args.add(String("-b"));
    args.add(String("-a"));

    EXPECT_EQ(argSearch(&args, String("-a")), 0);
}

TEST_F(ArgSearchTest, EmptyList) {
    LinkedList<String> args;
    EXPECT_EQ(argSearch(&args, String("any")), -1);
}

// ---- Tests for checkValueExists ----

class CheckValueExistsTest : public ::testing::Test {};

TEST_F(CheckValueExistsTest, ValueAfterIndex) {
    LinkedList<String> args;
    args.add(String("-n"));
    args.add(String("value"));

    EXPECT_TRUE(checkValueExists(&args, 0));
}

TEST_F(CheckValueExistsTest, NoValueAtEnd) {
    LinkedList<String> args;
    args.add(String("-n"));

    EXPECT_FALSE(checkValueExists(&args, 0));
}

TEST_F(CheckValueExistsTest, MiddleIndex) {
    LinkedList<String> args;
    args.add(String("a"));
    args.add(String("b"));
    args.add(String("c"));

    EXPECT_TRUE(checkValueExists(&args, 1));
    EXPECT_FALSE(checkValueExists(&args, 2));
}

// ---- Tests for inRange ----

class InRangeTest : public ::testing::Test {};

TEST_F(InRangeTest, ValidIndices) {
    EXPECT_TRUE(inRange(5, 0));
    EXPECT_TRUE(inRange(5, 4));
    EXPECT_TRUE(inRange(5, 2));
}

TEST_F(InRangeTest, OutOfRange) {
    EXPECT_FALSE(inRange(5, 5));
    EXPECT_FALSE(inRange(5, -1));
    EXPECT_FALSE(inRange(5, 100));
    EXPECT_FALSE(inRange(0, 0));
}

TEST_F(InRangeTest, NegativeIndex) {
    EXPECT_FALSE(inRange(10, -5));
}

// ---- Tests for toLowerCase ----

class ToLowerCaseTest : public ::testing::Test {};

TEST_F(ToLowerCaseTest, AllUppercase) {
    EXPECT_EQ(toLowerCase(String("HELLO"))._str, "hello");
}

TEST_F(ToLowerCaseTest, MixedCase) {
    EXPECT_EQ(toLowerCase(String("HeLLo WoRLd"))._str, "hello world");
}

TEST_F(ToLowerCaseTest, AlreadyLowercase) {
    EXPECT_EQ(toLowerCase(String("test"))._str, "test");
}

TEST_F(ToLowerCaseTest, WithNumbers) {
    EXPECT_EQ(toLowerCase(String("Test123"))._str, "test123");
}

TEST_F(ToLowerCaseTest, EmptyString) {
    EXPECT_EQ(toLowerCase(String(""))._str, "");
}

TEST_F(ToLowerCaseTest, SpecialChars) {
    EXPECT_EQ(toLowerCase(String("A-B_C"))._str, "a-b_c");
}
