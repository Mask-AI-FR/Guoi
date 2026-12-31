#include "settings/settings_file.hpp"
#include "support/bad_bytes.hpp"

#include <doctest/doctest.h>

#include <string>

using namespace guoi;

TEST_CASE("a spoiled settings file is said to be wrong, or takes a change like any other") {
    const test::BadBytes from{
        .examples = {"{\n  // words\n  \"theme\": \"dark\",\n  \"dark_theme\": \"guoi-dark\",\n  \"code_size\": 13,\n  \"shortcuts\": { \"save\": \"Ctrl+S\" }\n}\n", "{}", "",
                     "{\"code_size\": 1e9, \"theme\": 4, \"dark_theme\": \"rice\", \"smart_help\": \"yes\", \"accent\": \"green\", \"shortcuts\": []}", "Ctrl+Shift+P", "Ctrl+K Ctrl+S"},
        .pieces = {"\"theme\":", "\"dark_theme\":", "\"light_theme\":", "\"code_size\":", "\"smart_help\":", "\"shortcuts\":", "{", "}", ",", ":", "//", "/*", "*/", "\"", "Ctrl+", "Shift+", "Alt+", "+", "null"},
        .rounds = 2000};
    test::with_bad_bytes(from, [](std::string_view bytes, test::Chance& chance) {
        if (const auto keys = settings::keys_of(bytes)) CHECK(settings::keys_of(settings::text_of(*keys)) == keys);
        const settings::Reading reading = settings::read_settings(bytes);
        if (!reading.mistake.empty()) return;
        settings::Settings wanted = reading.settings;
        wanted.code_size = static_cast<float>(10 + chance() % 10);
        wanted.smart_help = chance() % 2 == 0;
        wanted.shortcuts["save"] = "Ctrl+S";
        const settings::Reading again = settings::read_settings(settings::changed_text(std::string(bytes), reading.settings, wanted));
        CHECK(again.mistake.empty());
        CHECK(again.settings.code_size == wanted.code_size);
        CHECK(again.settings.smart_help == wanted.smart_help);
    });
}
