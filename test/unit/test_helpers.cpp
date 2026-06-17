/**
 * Unit tests for general helper / utility logic found across
 * multiple modules: WiFiScan structs, LinkedList, and the
 * Arduino String mock itself (sanity checks).
 */
#include <gtest/gtest.h>
#include "Arduino.h"

// ---- Struct definitions from WiFiScan.h ----

struct ssid {
    String essid;
    int channel;
    int bssid[6];
    bool selected;
};

struct AccessPoint {
    String essid;
    int channel;
    int bssid[6];
    bool selected;
    int rssi;
};

struct Station {
    uint8_t mac[6];
    bool selected;
};

// ---- filterAccessPoints logic (extracted from CommandLine.cpp) ----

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

static void filterAccessPoints(
    LinkedList<AccessPoint>* access_points,
    String filter,
    int& count_selected,
    int& count_unselected
) {
    count_selected = 0;
    count_unselected = 0;

    LinkedList<String> filters;
    int start = 0;
    int end = filter.indexOf(" or ");
    while (end != -1) {
        filters.add(filter.substring(start, end));
        start = end + 4;
        end = filter.indexOf(" or ", start);
    }
    filters.add(filter.substring(start));

    for (int i = 0; i < access_points->size(); i++) {
        bool matchesFilter = false;
        for (int j = 0; j < filters.size(); j++) {
            String f = toLowerCase(filters.get(j));
            if (f.substring(0, 7) == String("equals ")) {
                String ssidEquals = f.substring(7);
                if ((ssidEquals.charAt(0) == '\"' && ssidEquals.charAt(ssidEquals.length()-1) == '\"' && ssidEquals.length() > 1) ||
                    (ssidEquals.charAt(0) == '\'' && ssidEquals.charAt(ssidEquals.length()-1) == '\'' && ssidEquals.length() > 1)) {
                    ssidEquals = ssidEquals.substring(1, ssidEquals.length()-1);
                }
                if (access_points->get(i).essid.equalsIgnoreCase(ssidEquals)) {
                    matchesFilter = true;
                    break;
                }
            } else if (f.substring(0, 9) == String("contains ")) {
                String ssidContains = f.substring(9);
                if ((ssidContains.charAt(0) == '\"' && ssidContains.charAt(ssidContains.length()-1) == '\"' && ssidContains.length() > 1) ||
                    (ssidContains.charAt(0) == '\'' && ssidContains.charAt(ssidContains.length()-1) == '\'' && ssidContains.length() > 1)) {
                    ssidContains = ssidContains.substring(1, ssidContains.length()-1);
                }
                String essid = toLowerCase(access_points->get(i).essid);
                if (essid.indexOf(ssidContains) != -1) {
                    matchesFilter = true;
                    break;
                }
            }
        }
        AccessPoint new_ap = access_points->get(i);
        new_ap.selected = matchesFilter;
        access_points->set(i, new_ap);

        if (matchesFilter) count_selected++;
        else count_unselected++;
    }
}

// ---- Tests for filterAccessPoints ----

class FilterAccessPointsTest : public ::testing::Test {
protected:
    LinkedList<AccessPoint> aps;

    void addAP(const char* name) {
        AccessPoint ap;
        ap.essid = String(name);
        ap.channel = 1;
        memset(ap.bssid, 0, sizeof(ap.bssid));
        ap.selected = false;
        ap.rssi = -50;
        aps.add(ap);
    }
};

TEST_F(FilterAccessPointsTest, EqualsFilterMatchesCaseInsensitive) {
    addAP("MyNetwork");
    addAP("Other");

    int sel = 0, unsel = 0;
    filterAccessPoints(&aps, "equals mynetwork", sel, unsel);
    EXPECT_EQ(sel, 1);
    EXPECT_EQ(unsel, 1);
    EXPECT_TRUE(aps.get(0).selected);
    EXPECT_FALSE(aps.get(1).selected);
}

TEST_F(FilterAccessPointsTest, ContainsFilter) {
    addAP("HomeNetwork");
    addAP("Office_WiFi");
    addAP("Guest");

    int sel = 0, unsel = 0;
    filterAccessPoints(&aps, "contains network", sel, unsel);
    EXPECT_EQ(sel, 1); // "homenetwork" contains "network"
    EXPECT_EQ(unsel, 2);
    EXPECT_TRUE(aps.get(0).selected);
}

TEST_F(FilterAccessPointsTest, MultipleFiltersWithOr) {
    addAP("Alpha");
    addAP("Beta");
    addAP("Gamma");

    int sel = 0, unsel = 0;
    filterAccessPoints(&aps, "equals alpha or equals gamma", sel, unsel);
    EXPECT_EQ(sel, 2);
    EXPECT_EQ(unsel, 1);
    EXPECT_TRUE(aps.get(0).selected);
    EXPECT_FALSE(aps.get(1).selected);
    EXPECT_TRUE(aps.get(2).selected);
}

TEST_F(FilterAccessPointsTest, QuotedFilterValue) {
    addAP("Test AP");
    addAP("Other");

    int sel = 0, unsel = 0;
    filterAccessPoints(&aps, "equals \"test ap\"", sel, unsel);
    EXPECT_EQ(sel, 1);
    EXPECT_TRUE(aps.get(0).selected);
}

TEST_F(FilterAccessPointsTest, NoMatchDeselectsAll) {
    addAP("Foo");
    addAP("Bar");

    int sel = 0, unsel = 0;
    filterAccessPoints(&aps, "equals nonexistent", sel, unsel);
    EXPECT_EQ(sel, 0);
    EXPECT_EQ(unsel, 2);
}

// ---- Tests for LinkedList ----

class LinkedListTest : public ::testing::Test {};

TEST_F(LinkedListTest, AddAndGet) {
    LinkedList<int> list;
    list.add(10);
    list.add(20);
    list.add(30);
    EXPECT_EQ(list.size(), 3);
    EXPECT_EQ(list.get(0), 10);
    EXPECT_EQ(list.get(1), 20);
    EXPECT_EQ(list.get(2), 30);
}

TEST_F(LinkedListTest, Set) {
    LinkedList<String> list;
    list.add(String("a"));
    list.add(String("b"));
    list.set(1, String("c"));
    EXPECT_EQ(list.get(1), String("c"));
}

TEST_F(LinkedListTest, Clear) {
    LinkedList<int> list;
    list.add(1);
    list.add(2);
    list.clear();
    EXPECT_EQ(list.size(), 0);
}

TEST_F(LinkedListTest, EmptyList) {
    LinkedList<int> list;
    EXPECT_EQ(list.size(), 0);
}

// ---- Arduino String mock sanity checks ----

class ArduinoStringTest : public ::testing::Test {};

TEST_F(ArduinoStringTest, BasicConstruction) {
    String s("hello");
    EXPECT_EQ(s.length(), 5u);
    EXPECT_EQ(s.charAt(0), 'h');
}

TEST_F(ArduinoStringTest, Concatenation) {
    String a("foo");
    String b("bar");
    String c = a + b;
    EXPECT_EQ(c._str, "foobar");
}

TEST_F(ArduinoStringTest, Substring) {
    String s("hello world");
    EXPECT_EQ(s.substring(6)._str, "world");
    EXPECT_EQ(s.substring(0, 5)._str, "hello");
}

TEST_F(ArduinoStringTest, IndexOf) {
    String s("abcdef");
    EXPECT_EQ(s.indexOf("cd"), 2);
    EXPECT_EQ(s.indexOf("xyz"), -1);
}

TEST_F(ArduinoStringTest, Trim) {
    String s("  hello  ");
    s.trim();
    EXPECT_EQ(s._str, "hello");
}

TEST_F(ArduinoStringTest, EqualsIgnoreCase) {
    String a("Hello");
    String b("HELLO");
    String c("world");
    EXPECT_TRUE(a.equalsIgnoreCase(b));
    EXPECT_FALSE(a.equalsIgnoreCase(c));
}

TEST_F(ArduinoStringTest, ToInt) {
    String s("42");
    EXPECT_EQ(s.toInt(), 42);
}

TEST_F(ArduinoStringTest, IntConstruction) {
    String s(123);
    EXPECT_EQ(s._str, "123");
}

// ---- ssid struct tests ----

class SsidStructTest : public ::testing::Test {};

TEST_F(SsidStructTest, DefaultValues) {
    ssid s;
    s.essid = String("TestSSID");
    s.channel = 6;
    s.selected = false;
    EXPECT_EQ(s.essid, String("TestSSID"));
    EXPECT_EQ(s.channel, 6);
    EXPECT_FALSE(s.selected);
}

TEST_F(SsidStructTest, SelectionToggle) {
    ssid s;
    s.selected = false;
    EXPECT_FALSE(s.selected);
    s.selected = true;
    EXPECT_TRUE(s.selected);
}

// ---- Station struct tests ----

class StationStructTest : public ::testing::Test {};

TEST_F(StationStructTest, MacAddress) {
    Station st;
    uint8_t mac[6] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF};
    memcpy(st.mac, mac, 6);
    st.selected = true;

    EXPECT_EQ(st.mac[0], 0xAA);
    EXPECT_EQ(st.mac[5], 0xFF);
    EXPECT_TRUE(st.selected);
}
