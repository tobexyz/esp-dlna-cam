// The settings of the camera: the limits, the JSON of the page, what is stored, and what a flat JSON object gives.
#include "check.h"
#include "flat_json.h"
#include "settings.h"

namespace {
bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }
}  // namespace

TEST(flat_json_reads_strings_numbers_and_booleans_of_the_top_level) {
    cam::FlatJson j;
    CHECK(j.parse("{\"name\":\"Hall \\\"1\\\"\",\"n\":42,\"neg\":-7,\"on\":true,\"off\":false,\"nothing\":null,\"u\":\"\\u00e4\\n\"}"));
    std::string s;
    CHECK(j.getString("name", s));
    CHECK_STR(s, "Hall \"1\"");
    long n = 0;
    CHECK(j.getInt("n", n));
    CHECK_EQ(n, 42L);
    CHECK(j.getInt("neg", n));
    CHECK_EQ(n, -7L);
    bool b = false;
    CHECK(j.getBool("on", b));
    CHECK(b);
    CHECK(j.getBool("off", b));
    CHECK(!b);
    CHECK(j.has("nothing"));
    CHECK(!j.getString("nothing", s));
    CHECK(j.getString("u", s));
    CHECK_STR(s, "\xC3\xA4\n");  // \u00e4 as UTF-8
    CHECK(!j.getInt("name", n));  // not a number
    CHECK(!j.getString("n", s));
    CHECK(!j.has("missing"));
}

TEST(flat_json_refuses_what_is_not_one_flat_object) {
    cam::FlatJson j;
    CHECK(!j.parse(""));
    CHECK(!j.parse("[1,2]"));
    CHECK(!j.parse("{\"a\":1} x"));
    CHECK(!j.parse("{\"a\":1"));
    CHECK(!j.parse("{\"a\":{\"b\":1}}"));  // nothing nested
    CHECK(!j.parse("{\"a\":[1]}"));
    CHECK(!j.parse("{\"a\" 1}"));
    CHECK(!j.parse("{a:1}"));
    CHECK(!j.parse("{\"a\":1.5e}"));
    CHECK(!j.parse("{\"a\":-}"));  // a sign without digits
    CHECK(!j.parse("{\"a\":1.}"));  // a point without a fraction
    CHECK(j.parse("  { }  "));
    CHECK(j.parse("{\"a\":1,\"a\":2}"));  // the last one wins
    long n = 0;
    CHECK(j.getInt("a", n));
    CHECK_EQ(n, 2L);
}

TEST(flat_json_a_number_with_a_fraction_is_not_an_integer) {
    cam::FlatJson j;
    CHECK(j.parse("{\"a\":1.5,\"b\":1e3,\"c\":99999999999999999999}"));
    long n = 0;
    CHECK(!j.getInt("a", n));
    CHECK(!j.getInt("b", n));
    CHECK(!j.getInt("c", n));  // out of range
    CHECK(j.parse("{\"big\":3000000000,\"edge\":2147483647,\"low\":-2147483648}"));
    CHECK(!j.getInt("big", n));  // more than a 32 bit integer (a long has 32 bits on the board)
    CHECK(j.getInt("edge", n));
    CHECK_EQ(n, 2147483647L);
    CHECK(j.getInt("low", n));
    CHECK_EQ(n, -2147483647L - 1);
    CHECK(j.parse("{\"a\":1.5}"));
    CHECK(j.has("a"));  // a key with a value that is not an integer is still there
}

TEST(settings_the_defaults_are_what_the_esp32_sends_without_a_stall) {
    cam::Settings s;
    CHECK_STR(s.deviceName, "ESP DLNA Cam");
    CHECK_STR(s.webPassword, "");
    CHECK_STR(s.size, "VGA");
    CHECK_EQ(s.quality, 12);
    CHECK_EQ(s.fps, 15);
    CHECK(!s.hmirror);
    CHECK(!s.vflip);
    int w = 0, h = 0;
    CHECK(cam::sizeOf(s.size, w, h));
    CHECK_EQ(w, 640);
    CHECK_EQ(h, 480);
}

TEST(settings_the_sizes_are_a_table_and_an_unknown_name_is_refused) {
    int w, h;
    CHECK(cam::sizeOf("QVGA", w, h));
    CHECK_EQ(w, 320);
    CHECK_EQ(h, 240);
    CHECK(cam::sizeOf("UXGA", w, h));
    CHECK_EQ(w, 1600);
    CHECK(!cam::sizeOf("vga", w, h));  // the names are exact
    CHECK(!cam::sizeOf("", w, h));
    CHECK(cam::sizeNames().size() >= 6);
    for (const std::string& n : cam::sizeNames()) CHECK(cam::sizeOf(n, w, h));
}

TEST(settings_a_patch_changes_what_it_names_and_leaves_the_rest) {
    cam::Settings s;
    std::string error;
    CHECK(cam::applyPatch("{\"deviceName\":\"Garden\",\"size\":\"SVGA\",\"quality\":20,\"fps\":10,\"hmirror\":true}", s, error));
    CHECK_STR(s.deviceName, "Garden");
    CHECK_STR(s.size, "SVGA");
    CHECK_EQ(s.quality, 20);
    CHECK_EQ(s.fps, 10);
    CHECK(s.hmirror);
    CHECK(!s.vflip);
    CHECK_STR(s.webPassword, "");
    CHECK(cam::applyPatch("{\"vflip\":true,\"unknownKey\":1}", s, error));  // unknown keys are ignored
    CHECK(s.vflip);
    CHECK_STR(s.deviceName, "Garden");
}

TEST(settings_a_patch_with_one_bad_value_changes_nothing) {
    cam::Settings s;
    cam::Settings before = s;
    std::string error;
    CHECK(!cam::applyPatch("{\"deviceName\":\"X\",\"quality\":2}", s, error));
    CHECK(!error.empty());
    CHECK_STR(s.deviceName, before.deviceName);
    CHECK_EQ(s.quality, before.quality);
    CHECK(!cam::applyPatch("{\"fps\":0}", s, error));
    CHECK(!cam::applyPatch("{\"fps\":26}", s, error));
    CHECK(!cam::applyPatch("{\"quality\":64}", s, error));
    CHECK(!cam::applyPatch("{\"quality\":3}", s, error));
    CHECK(!cam::applyPatch("{\"size\":\"HUGE\"}", s, error));
    CHECK(!cam::applyPatch("{\"deviceName\":\"\"}", s, error));
    CHECK(!cam::applyPatch("{\"deviceName\":\"" + std::string(41, 'a') + "\"}", s, error));
    CHECK(!cam::applyPatch("{\"deviceName\":\"a\\nb\"}", s, error));  // no control characters
    CHECK(!cam::applyPatch("{\"webPassword\":\"" + std::string(65, 'a') + "\"}", s, error));
    CHECK(!cam::applyPatch("{\"hmirror\":\"yes\"}", s, error));
    CHECK(!cam::applyPatch("{\"fps\":\"15\"}", s, error));
    CHECK(!cam::applyPatch("not json", s, error));
    CHECK_EQ(s.fps, before.fps);
    CHECK(cam::applyPatch("{\"quality\":4,\"fps\":25,\"deviceName\":\"" + std::string(40, 'a') + "\"}", s, error));  // the limits themselves are valid
    CHECK_EQ(s.quality, 4);
    CHECK_EQ(s.fps, 25);
    CHECK(cam::applyPatch("{\"quality\":63,\"fps\":1}", s, error));
}

TEST(settings_the_password_is_set_and_cleared_by_a_patch_and_never_sent_back) {
    cam::Settings s;
    std::string error;
    CHECK(cam::applyPatch("{\"webPassword\":\"secret1\"}", s, error));
    CHECK_STR(s.webPassword, "secret1");
    std::string page = cam::toPageJson(s);
    CHECK(!has(page, "secret1"));
    CHECK(has(page, "\"passwordSet\":true"));
    CHECK(has(page, "\"deviceName\":\"ESP DLNA Cam\""));
    CHECK(has(page, "\"size\":\"VGA\""));
    CHECK(has(page, "\"quality\":12"));
    CHECK(has(page, "\"hmirror\":false"));
    CHECK(cam::applyPatch("{\"webPassword\":\"\"}", s, error));
    CHECK_STR(s.webPassword, "");
    CHECK(has(cam::toPageJson(s), "\"passwordSet\":false"));
}

TEST(settings_what_is_stored_comes_back_and_a_damaged_text_gives_the_defaults) {
    cam::Settings s;
    std::string error;
    CHECK(cam::applyPatch("{\"deviceName\":\"Porch \\\"cam\\\"\",\"webPassword\":\"pw\",\"size\":\"XGA\",\"quality\":30,\"fps\":7,\"hmirror\":true,\"vflip\":true}", s, error));
    cam::Settings back = cam::loadSettings(cam::storeSettings(s));
    CHECK_STR(back.deviceName, s.deviceName);
    CHECK_STR(back.webPassword, "pw");  // the stored text has the password: it is the only place
    CHECK_STR(back.size, "XGA");
    CHECK_EQ(back.quality, 30);
    CHECK_EQ(back.fps, 7);
    CHECK(back.hmirror);
    CHECK(back.vflip);
    cam::Settings d = cam::loadSettings("garbage");
    CHECK_STR(d.deviceName, "ESP DLNA Cam");
    CHECK_EQ(d.fps, 15);
    cam::Settings partial = cam::loadSettings("{\"fps\":5}");
    CHECK_EQ(partial.fps, 5);
    CHECK_EQ(partial.quality, 12);
    cam::Settings bad = cam::loadSettings("{\"fps\":500,\"size\":\"nope\"}");  // invalid values: the defaults of those
    CHECK_EQ(bad.fps, 15);
    CHECK_STR(bad.size, "VGA");
}

TEST(settings_the_frame_interval_follows_the_frame_rate) {
    cam::Settings s;
    s.fps = 10;
    CHECK_EQ(cam::frameIntervalMs(s), 100);
    s.fps = 25;
    CHECK_EQ(cam::frameIntervalMs(s), 40);
    s.fps = 1;
    CHECK_EQ(cam::frameIntervalMs(s), 1000);
}
