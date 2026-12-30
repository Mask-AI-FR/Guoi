// The languages Guoi knows, read from languages/languages.json. Adding one
// means adding one entry there, nothing else.
#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace guoi::syntax {

struct Language {
    std::string id;   // "python"; also the name language servers use
    std::string name; // "Python", for people
    std::vector<std::string> endings;    // ".py"
    std::vector<std::string> file_names; // "Dockerfile"
    std::vector<std::string> programs;   // "python3", from a first line like #!/usr/bin/env python3
    std::vector<std::string> starts;     // "function ", when an ending is shared and only the first line can tell
    std::vector<std::string> paths;      // "nginx", when an ending is shared and a word in the path can tell
    std::vector<std::string> headers;    // "<?xml", a first line that tells it whatever the file is called
    std::string line_comment;            // "#", empty when it has none
    std::string first_comment;           // "*", only as the first sign of a line
    std::string block_open;              // "/*"
    std::string block_close;             // "*/"
    std::string quotes = "\"'";          // the signs around texts
    std::string text_open;               // """, in front of a text that can have several lines
    std::string text_close;
    int indent = 4;
    bool tabs = false;
    bool any_case = false; // "END" is the same word as "end"
    bool slots = false;    // can be a template: "{{ name }}" is no part of its own language
    // What names say, where no parser knows better.
    bool calls = false;      // "name(" is a function
    bool types = false;      // "Name" is a type and "NAME" a constant
    bool decorators = false; // "@name" is one
    bool commands = false;   // the first word of a line is what it sets: "listen 80;"
    bool styles = false;     // ".shop" is a class and "#336699" a colour
    std::vector<std::string> keywords;
    std::vector<std::string> names;     // keywords that look like every other name: "color" in a style sheet
    std::vector<std::string> own_types; // keywords that are types, beside "int" and the like: "error" in Go
    std::vector<std::string> sentences; // keywords and signs with plain words behind them: "echo"
    std::vector<std::string> defines;   // keywords in front of the name of a function or a type: "proc"
    std::string parser; // the parser library's name, empty for plain text
};

[[nodiscard]] const std::vector<Language>& languages();

// Never fails: an unknown file is plain text.
[[nodiscard]] const Language& language_for(const std::filesystem::path& path, std::string_view first_line = {});
[[nodiscard]] const Language& language_by_id(std::string_view id);
[[nodiscard]] const Language& plain_text();

// Only A to Z: for names of languages, endings and keywords.
[[nodiscard]] std::string lower_case(std::string_view text);

} // namespace guoi::syntax
