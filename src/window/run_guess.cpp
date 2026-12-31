#include "window/run_guess.hpp"

#include "json/json.hpp"
#include "platform/files.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <filesystem>
#include <optional>
#include <string_view>

namespace guoi::window {

namespace {

namespace fs = std::filesystem;

// Project files are small. A bigger one is something else.
constexpr std::uintmax_t kLargest = 1u << 20;

struct Look {
    fs::path root;
    std::vector<RunGuess> out;

    [[nodiscard]] bool has(std::string_view name) const {
        std::error_code error;
        return fs::exists(root / name, error);
    }
    [[nodiscard]] std::string text(std::string_view name) const {
        const auto bytes = platform::read_file(root / name, kLargest);
        return bytes ? *bytes : std::string();
    }
    void add(std::string command, std::string_view from) {
        const bool known = std::ranges::any_of(out, [&](const RunGuess& one) { return one.command == command; });
        if (!known) out.push_back({std::move(command), std::string(from), false});
    }
};

std::vector<std::string_view> lines_of(std::string_view text) {
    std::vector<std::string_view> out;
    while (!text.empty()) {
        const std::size_t end = std::min(text.find('\n'), text.size());
        out.push_back(text.substr(0, end));
        text.remove_prefix(std::min(end + 1, text.size()));
    }
    return out;
}

// ── One function per kind of project ───────────────────────────────────────

void node(Look& look) {
    if (!look.has("package.json")) return;
    const std::optional<json::Value> package = json::parse(look.text("package.json"));
    if (!package) return;
    std::string with = "npm run ";
    if (look.has("pnpm-lock.yaml")) with = "pnpm run ";
    else if (look.has("yarn.lock")) with = "yarn run ";
    else if (look.has("bun.lock") || look.has("bun.lockb")) with = "bun run ";
    const json::Value& scripts = (*package)["scripts"];
    for (const std::string_view name : {"dev", "start", "serve", "preview", "test"}) {
        if (scripts[name].is_string()) look.add(with + std::string(name), "package.json");
    }
}

bool is_program(const Look& look, const fs::path& go_file) { return look.text(go_file.string()).find("package main") != std::string::npos; }

void go(Look& look) {
    if (!look.has("go.mod")) return;
    std::error_code error;
    if (look.has("main.go") && is_program(look, "main.go")) look.add("go run .", "go.mod");
    // Bigger projects keep one folder per program there.
    for (const fs::directory_entry& one : platform::entries_in(look.root / "cmd")) {
        const std::string name = one.path().filename().string();
        if (one.is_directory(error) && fs::exists(one.path() / "main.go", error)) look.add("go run " + shell_word("./cmd/" + name), "go.mod");
    }
    look.add("go test ./...", "go.mod");
}

void rust(Look& look) {
    if (!look.has("Cargo.toml")) return;
    // A library has nothing to start, but its tests show whether it works.
    const bool program = look.has("src/main.rs") || look.has("src/bin") || look.text("Cargo.toml").find("[[bin]]") != std::string::npos ||
                         look.text("Cargo.toml").find("[workspace]") != std::string::npos;
    if (program) look.add("cargo run", "Cargo.toml");
    look.add("cargo test", "Cargo.toml");
}

std::string_view without_edges(std::string_view words, std::string_view edges) {
    words.remove_prefix(std::min(words.find_first_not_of(edges), words.size()));
    return words.substr(0, words.find_last_not_of(edges) + 1);
}

// A project can bring many; the menu beside Run lists them all.
constexpr std::size_t kMostCommands = 5;

// The name before "=". Nothing when it is no plain one, such as "--help" or one
// with blanks: it becomes a part of what a shell reads.
std::string command_in(std::string_view line) {
    const std::size_t end = line.find('=');
    if (end == std::string_view::npos) return {};
    const std::string_view name = without_edges(line.substr(0, end), " \t\"'");
    if (name.empty() || !std::isalnum(static_cast<unsigned char>(name.front()))) return {};
    const auto plain = [](unsigned char c) { return std::isalnum(c) || c == '-' || c == '_' || c == '.'; };
    return std::ranges::all_of(name, plain) ? std::string(name) : std::string();
}

// The commands a Python project gives itself, such as `shop = "shop.main:run"`.
std::vector<std::string> own_commands(std::string_view pyproject) {
    std::vector<std::string> out;
    bool inside = false;
    for (const std::string_view line : lines_of(pyproject)) {
        if (line.starts_with('[')) inside = line.starts_with("[project.scripts]") || line.starts_with("[tool.poetry.scripts]");
        std::string command = inside ? command_in(line) : std::string();
        if (!command.empty() && out.size() < kMostCommands) out.push_back(std::move(command));
    }
    return out;
}

// They exist only where the project was installed, or with a tool that does it.
std::string way_to(const std::string& own_command, const Look& look) {
    if (look.has("uv.lock")) return "uv run " + own_command;
    if (look.has("poetry.lock")) return "poetry run " + own_command;
    for (const std::string folder : {".venv/bin/", "venv/bin/"}) {
        if (look.has(folder + own_command)) return folder + own_command;
    }
    return {};
}

void python(Look& look) {
    std::string with = "python3 ";
    if (look.has("uv.lock")) with = "uv run ";
    else if (look.has("poetry.lock")) with = "poetry run python ";
    else if (look.has(".venv/bin/python")) with = ".venv/bin/python ";
    else if (look.has("venv/bin/python")) with = "venv/bin/python ";
    if (look.has("manage.py")) look.add(with + "manage.py runserver", "manage.py");
    for (const std::string& name : own_commands(look.text("pyproject.toml"))) {
        const std::string command = way_to(name, look);
        if (!command.empty()) look.add(command, "pyproject.toml");
    }
    for (const std::string_view name : {"main.py", "app.py", "__main__.py"}) {
        if (look.has(name)) look.add(with + std::string(name), name);
    }
}

void make(Look& look) {
    const std::string_view name = look.has("Makefile") ? "Makefile" : look.has("makefile") ? "makefile" : look.has("GNUmakefile") ? "GNUmakefile" : "";
    if (name.empty()) return;
    const std::string text = look.text(name);
    for (const std::string_view target : {"run", "dev", "start", "serve"}) {
        const bool there = std::ranges::any_of(lines_of(text), [target](std::string_view line) {
            return line.starts_with(target) && line.substr(target.size()).starts_with(':') && !line.substr(target.size()).starts_with(":=");
        });
        if (there) look.add("make " + std::string(target), name);
    }
    look.add("make", name);
}

struct Simple {
    std::string_view file;
    std::string_view command;
};
// Projects where the name of one file says it all.
constexpr std::array<Simple, 13> kSimple = {{{"deno.json", "deno task dev"},
                                             {"build.gradle.kts", "./gradlew run"},
                                             {"build.gradle", "./gradlew run"},
                                             {"pom.xml", "mvn compile exec:java"},
                                             {"pubspec.yaml", "flutter run"},
                                             {"mix.exs", "mix run --no-halt"},
                                             {"bin/rails", "bin/rails server"},
                                             {"artisan", "php artisan serve"},
                                             {"CMakeLists.txt", "cmake -B build && cmake --build build"},
                                             {"compose.yaml", "docker compose up"},
                                             {"compose.yml", "docker compose up"},
                                             {"docker-compose.yml", "docker compose up"},
                                             {"docker-compose.yaml", "docker compose up"}}};

// ── The file on screen ─────────────────────────────────────────────────────

struct Starter {
    std::string_view endings; // "|.sh|.bash|"
    std::string_view command; // %f is the file, %o the program made from it
};
constexpr std::array<Starter, 24> kStarters = {{{"|.py|", "python3 %f"},
                                                {"|.js|.mjs|.cjs|.ts|.mts|", "node %f"},
                                                {"|.go|", "go run %f"},
                                                {"|.sh|.bash|", "bash %f"},
                                                {"|.zsh|", "zsh %f"},
                                                {"|.fish|", "fish %f"},
                                                {"|.rb|", "ruby %f"},
                                                {"|.php|", "php %f"},
                                                {"|.rs|", "rustc %f -o %o && %o"},
                                                {"|.c|", "gcc %f -o %o && %o"},
                                                {"|.cpp|.cc|.cxx|", "g++ -std=c++20 %f -o %o && %o"},
                                                {"|.java|", "java %f"},
                                                {"|.swift|", "swift %f"},
                                                {"|.kts|", "kotlinc -script %f"},
                                                {"|.dart|", "dart run %f"},
                                                {"|.lua|", "lua %f"},
                                                {"|.pl|", "perl %f"},
                                                {"|.r|", "Rscript %f"},
                                                {"|.jl|", "julia %f"},
                                                {"|.exs|", "elixir %f"},
                                                {"|.hs|", "runghc %f"},
                                                {"|.zig|", "zig run %f"},
                                                {"|.nim|", "nim r %f"},
                                                {"|.html|.htm|", "xdg-open %f"}}};

std::string filled_in(std::string_view pattern, const std::string& file, const std::string& program) {
    std::string out;
    for (std::size_t i = 0; i < pattern.size(); ++i) {
        if (pattern[i] != '%') out += pattern[i];
        else out += pattern[++i] == 'f' ? file : program;
    }
    return out;
}

std::string command_for(const fs::path& root, const fs::path& file, const fs::path& build_folder) {
    std::string ending = file.extension().string();
    std::ranges::transform(ending, ending.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (ending.empty()) return {};
    const std::string wanted = "|" + ending + "|";
    const auto starter = std::ranges::find_if(kStarters, [&](const Starter& one) { return one.endings.find(wanted) != std::string_view::npos; });
    if (starter == kStarters.end()) return {};
    fs::path shown = file.lexically_relative(root);
    if (shown.empty() || shown.string().starts_with("..")) shown = file;
    // A file named "-c.py" would be read as an option.
    std::string name = shown.string();
    if (name.starts_with('-')) name = "./" + name;
    return filled_in(starter->command, shell_word(name), shell_word((build_folder / file.stem()).string()));
}

} // namespace

std::string shell_word(const std::string& word) {
    const auto plain = [](unsigned char c) { return std::isalnum(c) || std::string_view("_-./:@%+=,").find(static_cast<char>(c)) != std::string_view::npos; };
    if (!word.empty() && std::ranges::all_of(word, plain)) return word;
    std::string out = "'";
    for (const char c : word) {
        if (c == '\'') out += "'\\''";
        else out += c;
    }
    return out + "'";
}

std::vector<RunGuess> guess_run(const std::string& root, const std::string& file, const std::string& build_folder) {
    Look look{root, {}};
    if (!root.empty()) {
        node(look);
        rust(look);
        go(look);
        python(look);
        // A Makefile often only wraps the tools above, so those come first.
        make(look);
        for (const Simple& one : kSimple) {
            if (look.has(one.file)) look.add(std::string(one.command), one.file);
        }
    }
    if (!file.empty()) {
        const std::string command = command_for(root, file, build_folder);
        const auto same = std::ranges::find(look.out, command, &RunGuess::command);
        if (!command.empty() && same == look.out.end()) look.out.push_back({command, fs::path(file).filename().string(), true});
    }
    return look.out;
}

} // namespace guoi::window
