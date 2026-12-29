#ifdef CATCH2_V3
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators_range.hpp>
#else
#include <catch2/catch.hpp>
#endif
#include "icase.h"
#include "thchenc.h"
#include "thchencdata.h"
#include "thparse.h"
#include "thcsdata.h"
#include "thsvg.h"

using namespace std::string_literals;

TEST_CASE("icase_equal")
{
    const icase_equal comparator;
    REQUIRE(comparator("", ""));
    REQUIRE(comparator("hello", "hello"));
    REQUIRE(comparator("hello", "HELLO"s));
    REQUIRE(comparator("hElLo"s, "HELLO"));
    REQUIRE(comparator("HeLlo"s, "hello"s));

    REQUIRE_FALSE(comparator("hello", "world"));
    REQUIRE_FALSE(comparator("hello", "world!"));
    REQUIRE_FALSE(comparator("hello"s, "WORLD"s));
}

TEST_CASE("icase_less")
{
    const icase_less comparator;
    REQUIRE(comparator("hello", "world"));
    REQUIRE(comparator("hello", "World"));
    REQUIRE(comparator("Hello", "world"));
    REQUIRE(comparator("Hello", "World"));
    REQUIRE_FALSE(comparator("hello", "aworld"s));
    REQUIRE_FALSE(comparator("hello"s, "HELLO"));
    REQUIRE_FALSE(comparator("HELLO"s, "hello"s));
}

TEST_CASE("thstok")
{
    SECTION("case sensitive")
    {
        static const thstok test_data[] = {
            {"IJTSK03", TTCS_IJTSK03},
            {"JTSK", TTCS_JTSK},
            {"JTSK03", TTCS_JTSK03},
            {"LAT-LONG", TTCS_LAT_LONG},
            {"LONG-LAT", TTCS_LONG_LAT},
            {"OSGB:HA", TTCS_OSGB_HA},
            {"OSGB:HB", TTCS_OSGB_HB},
            {"OSGB:HC", TTCS_OSGB_HC},
            {"OSGB:HD", TTCS_OSGB_HD},
            {nullptr, TTCS_UNKNOWN}};

        SECTION("missing key") 
        {
            REQUIRE(thcasematch_token("not there", test_data) == TTCS_UNKNOWN);
        }

        auto values = GENERATE(from_range(std::begin(test_data), std::end(test_data)-1));
        REQUIRE(thcasematch_token(values.s, test_data) == values.tok);
    }

    SECTION("case insensitive")
    {
        static const thstok test_data[] = {
            {"IJTSK03", TTCS_IJTSK03},
            {"JTSK", TTCS_JTSK},
            {"JTSK03", TTCS_JTSK03},
            {"LAT-LONG", TTCS_LAT_LONG},
            {"local", TTCS_LOCAL},
            {"LONG-LAT", TTCS_LONG_LAT},
            {"OSGB:HA", TTCS_OSGB_HA},
            {"OSGB:HB", TTCS_OSGB_HB},
            {"OSGB:HC", TTCS_OSGB_HC},
            {"OSGB:HD", TTCS_OSGB_HD},
            {nullptr, TTCS_UNKNOWN}};

        SECTION("missing key")
        {
            REQUIRE(thcasematch_token("not there", test_data) == TTCS_UNKNOWN);
        }
        
        auto values = GENERATE(from_range(std::begin(test_data), std::end(test_data)-1));
        REQUIRE(thcasematch_token(values.s, test_data) == values.tok);
    }
}

TEST_CASE("sanitize_xml_id", "[string]")
{
    CHECK(sanitize_xml_id("") == "_");
    CHECK(sanitize_xml_id("1a") == "_1a");
    CHECK(sanitize_xml_id("a1") == "a1");
    CHECK(sanitize_xml_id(":a1_:") == ":a1_:");
    CHECK(sanitize_xml_id("@a/b") == "_a_b");
    CHECK(sanitize_xml_id("!@#$%^&*()[X]") == "___________X_");
}

TEST_CASE("thsplit_words")
{
    CHECK(thsplit_words("").empty());
    CHECK(thsplit_words(" \t\n\r").empty());

    const auto words = thsplit_words("  first\tsecond\nthird  ");
    const std::vector<std::string_view> expected{"first", "second", "third"};
    CHECK(words == expected);
}

TEST_CASE("thsplit_strings")
{
    CHECK(thsplit_strings("", ':').empty());
    CHECK(thsplit_strings("::::", ':').empty());

    const auto parts = thsplit_strings("::first::second:", ':');
    const std::vector<std::string_view> expected{"first", "second"};
    CHECK(parts == expected);

    const auto unsplit = thsplit_strings("single", ':');
    const std::vector<std::string_view> single_expected{"single"};
    CHECK(unsplit == single_expected);
}

TEST_CASE("thdecode")
{
    CHECK(thdecode(TT_UTF_8, "äbc") == "\xC3\xA4" "bc");
    CHECK(thdecode(TT_ISO8859_1, "äbc") == "\xE4" "bc");
}

TEST_CASE("thencode")
{
    CHECK(thencode("äbc", TT_UTF_8) == "\xC3\xA4" "bc");
    CHECK(thencode("\xE4" "bc", TT_ISO8859_1) == "\xC3\xA4" "bc");
}

TEST_CASE("thdecode_tex")
{
    CHECK(thdecode_tex("") == "");
    CHECK(thdecode_tex("plain text") == "plain text");
    CHECK(thdecode_tex(R"(%_&$#@~`^*\{}|")") == R"(\%\_\&\$\#\@\~\`\^\*\\\{\}\|\")");
    CHECK(thdecode_tex("room_1 & 50%") == R"(room\_1 \& 50\%)");
    CHECK(thdecode_tex("caf\xC3\xA9") == "caf\xC3\xA9");
}

TEST_CASE("thdecode_sql")
{
    CHECK(thdecode_sql("") == "NULL");
    CHECK(thdecode_sql("SELECT Lorem FROM Ipsum;") == "'SELECT Lorem FROM Ipsum;'");
    CHECK(thdecode_sql("Let's test quotes.") == "'Let''s test quotes.'");
    CHECK(thdecode_sql("'''''") == "''''''''''''");
}

TEST_CASE("thdecode_mp")
{
    CHECK(thdecode_mp("") == "");
    CHECK(thdecode_mp("plain text") == "plain text");
    CHECK(thdecode_mp("a\tb\nc") == "a b c");
    CHECK(thdecode_mp("say \"hello\"") == "say \"&dtto&\"hello\"&dtto&\"");
    CHECK(thdecode_mp("caf\xC3\xA9") == "caf\xC3\xA9");
    CHECK(thdecode_mp("caf\xC3\xA9\t\"x\"\nend") == "caf\xC3\xA9 \"&dtto&\"x\"&dtto&\" end");
}

TEST_CASE("thdecode_arg")
{
    CHECK(thdecode_arg("") == "");
    CHECK(thdecode_arg("plain-argument") == "plain-argument");
    CHECK(thdecode_arg("caf\xC3\xA9") == "caf\xC3\xA9");
    CHECK(thdecode_arg("with space") == R"("with space")");
    CHECK(thdecode_arg(R"(say "hello")") == R"("say ""hello""")");
    CHECK(thdecode_arg("line\tbreak\n") == "\"line\tbreak\n\"");
    CHECK(thdecode_arg("control\x01byte") == "\"control\x01byte\"");
}

TEST_CASE("thdecode_c")
{
    CHECK(thdecode_c("") == "");
    CHECK(thdecode_c("plain text") == "plain text");
    CHECK(thdecode_c(R"(say "hello" with \)") == R"(say \"hello\" with \\)");

    const std::string del(1, static_cast<char>(127));
    CHECK(thdecode_c(del) == del);

    const std::string bytes("\x01\x1F\x80\xFF", 4);
    CHECK(thdecode_c(bytes) == R"(""\x01""""\x1F""""\x80""""\xFF"")");
}

TEST_CASE("thdecode_tcl")
{
    CHECK(thdecode_tcl("") == "");
    CHECK(thdecode_tcl("plain text") == "plain text");
    CHECK(thdecode_tcl(R"(say "hello" [world] with \)") == R"(say \042hello\042 \133world] with \\)");

    const std::string bytes("\x01\x1F\x80\xFF", 4);
    CHECK(thdecode_tcl(bytes) == R"(\001\037\200\377)");

    const std::string del(1, static_cast<char>(127));
    CHECK(thdecode_tcl(del) == del);
}
