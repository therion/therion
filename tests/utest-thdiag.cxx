#include "thdiag.h"
#include "thexception.h"

#ifdef CATCH2_V3
#include <catch2/catch_test_macros.hpp>
#else
#include <catch2/catch.hpp>
#endif

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

TEST_CASE("thdiag_json_string")
{
    SECTION("plain text")
    {
        REQUIRE(thdiag_json_string("cave.th") == "\"cave.th\"");
        REQUIRE(thdiag_json_string("") == "\"\"");
    }

    SECTION("escaped characters")
    {
        REQUIRE(thdiag_json_string("object not found -- \"x\"") == "\"object not found -- \\\"x\\\"\"");
        REQUIRE(thdiag_json_string("C:\\data\\cave.th") == "\"C:\\\\data\\\\cave.th\"");
        REQUIRE(thdiag_json_string("a\nb\tc\rd") == "\"a\\nb\\tc\\rd\"");
        REQUIRE(thdiag_json_string(std::string("a\x01" "b\x1f", 4)) == "\"a\\u0001b\\u001f\"");
    }

    SECTION("UTF-8 is kept")
    {
        REQUIRE(thdiag_json_string("jasky\xC5\x88" "a \xF0\x9F\xA6\x87") == "\"jasky\xC5\x88" "a \xF0\x9F\xA6\x87\"");
    }

    SECTION("invalid UTF-8 is replaced")
    {
        const std::string r = "\xEF\xBF\xBD";
        REQUIRE(thdiag_json_string("a\xFF" "b") == "\"a" + r + "b\"");  // invalid byte
        REQUIRE(thdiag_json_string("a\xC5") == "\"a" + r + "\"");  // truncated sequence
        REQUIRE(thdiag_json_string("\xC0\xAF") == "\"" + r + r + "\"");  // overlong
        REQUIRE(thdiag_json_string("\xED\xA0\x80") == "\"" + r + r + r + "\"");  // surrogate
    }
}

TEST_CASE("thdiag")
{
    thdiag diag;

    SECTION("no messages")
    {
        const std::string json = diag.to_json(false);
        REQUIRE(json.find("\"format\": \"therion-diagnostics\"") != std::string::npos);
        REQUIRE(json.find("\"status\": \"ok\"") != std::string::npos);
        REQUIRE(json.find("\"diagnostics\": []") != std::string::npos);
    }

    SECTION("messages")
    {
        diag.add(thdiag_severity::warning, "first");
        diag.add(thdiag_severity::warning, "second", thobjectsrc("cave.th", 42));
        diag.add(thdiag_severity::error, "third",
            {thobjectsrc("cave.th", 7), {thdiag_object{"station", "1", "upper.cave", "1@upper"}}});
        REQUIRE(diag.get_records().size() == 3);

        const std::string json = diag.to_json(true);
        REQUIRE(json.find("\"status\": \"error\"") != std::string::npos);
        REQUIRE(json.find("    {\"severity\": \"warning\", \"message\": \"first\"},\n") != std::string::npos);
        REQUIRE(json.find("    {\"severity\": \"warning\", \"file\": \"cave.th\", \"line\": 42, \"message\": \"second\"},\n") != std::string::npos);
        REQUIRE(json.find("    {\"severity\": \"error\", \"file\": \"cave.th\", \"line\": 7, \"message\": \"third\", "
            "\"objects\": [{\"type\": \"station\", \"name\": \"1\", \"survey\": \"upper.cave\", \"reference\": \"1@upper\"}]}\n") != std::string::npos);

        REQUIRE(diag.to_json(false).find("\"status\": \"warning\"") != std::string::npos);
    }
}

TEST_CASE("thdiag output file")
{
    static const std::string file_name = "test-diagnostics.json";
    {
        std::ofstream stale(file_name);
        stale << "stale";
    }

    thdiag diag;
    diag.set_output_file(file_name);
    REQUIRE_FALSE(std::filesystem::exists(file_name));  // removed at once

    auto read_file = [&]() {
        std::ifstream in(file_name);
        std::stringstream ss;
        ss << in.rdbuf();
        return ss.str();
    };

    diag.add(thdiag_severity::warning, "first");
    diag.write(false);
    REQUIRE(read_file() == diag.to_json(false));

    // a message reported after the file was written (at exit) rewrites it
    diag.add(thdiag_severity::warning, "late");
    REQUIRE(read_file().find("\"late\"") != std::string::npos);

    std::filesystem::remove(file_name);
}

TEST_CASE("thexception structured part")
{
    const thdiag_object station{"station", "1", "cave", "1"};

    SECTION("located message")
    {
        thexception e(thobjectsrc("cave.th", 3), "station does not exist -- 1");
        REQUIRE(std::string(e.what()) == "cave.th [3] -- station does not exist -- 1");
        REQUIRE(e.get_message() == "station does not exist -- 1");
        REQUIRE(e.get_info().has_source);
        REQUIRE(e.get_info().file == "cave.th");
        REQUIRE(e.get_info().line == 3);
    }

    SECTION("located chained exception keeps the objects")
    {
        thexception e(thobjectsrc("cave.th", 5), thexception("station doesn't exist -- 1", {station}));
        REQUIRE(std::string(e.what()) == "cave.th [5] -- station doesn't exist -- 1");
        REQUIRE(e.get_message() == "station doesn't exist -- 1");
        REQUIRE(e.get_info().line == 5);
        REQUIRE(e.get_info().objects.size() == 1);
        REQUIRE(e.get_info().objects[0].name == "1");
    }

    SECTION("innermost location is kept")
    {
        thexception e(thobjectsrc("thconfig", 2), thexception(thobjectsrc("cave.th", 9), "error"));
        REQUIRE(std::string(e.what()) == "thconfig [2] -- cave.th [9] -- error");
        REQUIRE(e.get_message() == "error");
        REQUIRE(e.get_info().file == "cave.th");
        REQUIRE(e.get_info().line == 9);
    }

    SECTION("chaining with a text prefix")
    {
        thexception e("file import", thexception(thobjectsrc("cave.th", 4), "error"));
        REQUIRE(std::string(e.what()) == "file import -- cave.th [4] -- error");
        REQUIRE(e.get_message() == "file import -- error");
        REQUIRE(e.get_info().file == "cave.th");
    }

    SECTION("located message with a chained exception")
    {
        thexception e(thobjectsrc("cave.th", 6), "error processing map reference -- m1", thexception("inner", {station}));
        REQUIRE(std::string(e.what()) == "cave.th [6] -- error processing map reference -- m1 -- inner");
        REQUIRE(e.get_message() == "error processing map reference -- m1 -- inner");
        REQUIRE(e.get_info().line == 6);
        REQUIRE(e.get_info().objects.size() == 1);
    }

    SECTION("standard exception")
    {
        thexception e(thobjectsrc("cave.th", 1), std::runtime_error("runtime error"));
        REQUIRE(std::string(e.what()) == "cave.th [1] -- runtime error");
        REQUIRE(e.get_message() == "runtime error");
    }
}
