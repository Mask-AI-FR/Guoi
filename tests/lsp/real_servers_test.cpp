// Installs real servers through Guoi's own code and asks them things. It uses
// the internet, so it runs only when somebody wants it:
//   GUOI_SERVERS=pyright,typescript XDG_DATA_HOME=<a folder> guoi_lsp_tests --no-skip -tc="the servers*"
#include "lsp/installer.hpp"
#include "lsp/recipe.hpp"
#include "lsp/servers.hpp"
#include "lsp/window_loop.hpp"
#include "platform/files.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <string>
#include <vector>

using namespace guoi;
using namespace guoi::lsp;
namespace fs = std::filesystem;

namespace {

struct Sample {
    std::string id;       // of the recipe
    std::string language; // its id
    std::string file;
    std::string text;
    std::string at;        // suggestions are asked for right after these words
    std::string suggested; // one of the labels begins with this
    std::string problem;   // one of the messages has this in it; empty: none is expected
    std::string word;      // the pointer rests where the | is...
    std::string explained; // ...and this is in the card; empty: not asked
    std::map<std::string, std::string> others = {}; // more files of the project
};

const std::vector<Sample> kSamples = {
    {"pyright", "python", "shop.py", "def price(count: int) -> float:\n    \"\"\"What it costs.\"\"\"\n    return count * 2.5\n\nprice(\"two\")\nprice(1).\n", "price(1).", "is_integer", "cannot be assigned", "pr|ice(\"two", "What it costs"},
    {"typescript", "typescript", "shop.ts", "/** What it costs. */\nfunction price(count: number): number { return count * 2.5; }\nprice(\"two\");\nprice(1).\n", "price(1).", "toFixed", "not assignable", "pr|ice(\"two", "What it costs"},
    {"typescript", "typescriptreact", "shop.tsx", "const Shop = (p: { count: number }) => <p>{p.count}</p>;\nexport default () => <Shop coun />;\n", "<Shop coun", "count", "", "<Sh|op", "count: number", {{"tsconfig.json", "{\"compilerOptions\": {\"jsx\": \"preserve\"}}"}}},
    {"typescript", "javascript", "shop.js", "/** What it costs. */\nfunction price(count) { return count * 2.5; }\nprice(1).\n", "price(1).", "toFixed", "", "pr|ice(1", "What it costs"},
    {"rust-analyzer", "rust", "src/main.rs", "/// What it costs.\nfn price(count: i32) -> i32 { count * 2 }\nstruct Order { count: i32 }\nfn main() {\n    let order = Order { count: 1 };\n    price(\"two\");\n    order.\n}\n", "    order.", "count", "expected", "pr|ice(\"two", "What it costs", {{"Cargo.toml", "[package]\nname = \"shop\"\nversion = \"0.1.0\"\nedition = \"2021\"\n"}}},
    {"gopls", "go", "main.go", "package main\n\n// Price is what it costs.\nfunc Price(count int) int { return count * 2 }\n\ntype Order struct{ Count int }\n\nfunc main() {\n\torder := Order{}\n\tPrice(\"two\")\n\torder.\n}\n", "\torder.", "Count", "", "Pr|ice(\"two", "what it costs", {{"go.mod", "module shop\n\ngo 1.21\n"}}},
    {"clangd", "c", "shop.c", "/// What it costs.\nint price(int count);\nstruct order { int count; };\nint main(void) {\n    struct order o = {1};\n    int x = \"two\";\n    o.\n}\n", "    o.", "count", "ncompatible", "pr|ice(int", "What it costs"},
    {"html", "html", "index.html", "<!doctype html>\n<html><body>\n<di\n</body></html>\n", "<di", "div", "", "<bo|dy", "content"},
    {"css", "css", "a.css", "a {\n  colr: red;\n  disp\n}\n", "disp", "display", "olr", "", ""},
    {"json", "json", "package.json", "{\n  \"name\": \"shop\",\n  \"version\": 5,\n  \"\"\n}\n", "  \"", "dependencies", "Incorrect type", "ver|sion", "Version"},
    {"bash", "shellscript", "a.sh", "#!/bin/bash\n# What it costs.\nprice() { echo 1; }\npri\nif true; then\n", "\npri", "price", "", "", ""},
    {"yaml", "yaml", "docker-compose.yml", "services:\n  web:\n    imag\n", "    imag", "image", "", "serv|ices", "service"},
    {"docker", "dockerfile", "Dockerfile", "FROM alpine\nRNU ls\nWORK\n", "\nWORK", "WORKDIR", "RNU", "FR|OM", "baseImage"},
    {"vue", "vue", "App.vue", "<script setup lang=\"ts\">\n/** What it costs. */\nconst order = { count: 1 };\nconst x: number = \"two\";\norder.\n</script>\n<template><div>{{ order.count }}</div></template>\n", "\norder.", "count", "not assignable", "const or|der", "count: number"},
    {"svelte", "svelte", "App.svelte", "<script lang=\"ts\">\n  /** What it costs. */\n  const order = { count: 1 };\n  const x: number = \"two\";\n  order.\n</script>\n<p>{order.count}</p>\n", "\n  order.", "count", "not assignable", "{or|der", "count: number"},
    {"astro", "astro", "a.astro", "---\nconst order = { count: 1 };\nconst x: number = \"two\";\norder.\n---\n<p>{order.count}</p>\n", "\norder.", "count", "not assignable", "{or|der", "count: number"},
    {"prisma", "prisma", "schema.prisma", "datasource db {\n  provider = \"sqlite\"\n}\nmodel Order {\n  id Int @id\n  count Strin\n}\n", "Strin", "String", "Strin", "", ""},
    {"lua", "lua", "a.lua", "local order = { count = 1 }\nlocal x = order.\n", "= order.", "count", "", "or|der =", "count"},
    {"csharp", "csharp", "Program.cs", "var order = new Order(1);\nint x = \"two\";\nSystem.Console.WriteLine(order.);\n/// <summary>What it costs.</summary>\nrecord Order(int Count);\n", "(order.", "Count", "string", "new Or|der", "Order", {{"shop.csproj", "<Project Sdk=\"Microsoft.NET.Sdk\"><PropertyGroup><OutputType>Exe</OutputType><TargetFramework>net11.0</TargetFramework></PropertyGroup></Project>\n"}}},
    {"marksman", "markdown", "a.md", "# Shop\n\nSee [[Nothing]] and [[Pri\n", "and [[Pri", "Price", "Nothing", "", "", {{"b.md", "# Price list\n\nText.\n"}, {".marksman.toml", ""}}},
    {"tombi", "toml", "Cargo.toml", "[package]\nname = \"shop\"\nversio\nedition = 5\n", "\nversio", "version", "expected", "", ""},
    {"terraform", "terraform", "main.tf", "variable \"count_of\" {\n  typ\n}\noutput \"a\" {\n  value = vra.count_of\n}\n", "  typ", "type", "", "vari|able", "ariable"},
    {"texlab", "latex", "a.tex", "\\documentclass{article}\n\\begin{document}\n\\sect\n\\end{document}\n", "\\sect", "section", "", "", ""},
    {"xml", "xml", "a.xml", "<shop>\n  <order count=\"1\"/>\n  <or\n</shop>\n", "  <or", "order", "", "", ""},
    {"cmake", "cmake", "CMakeLists.txt", "cmake_minimum_required(VERSION 3.20)\nproje\n", "\nproje", "project", "", "", ""},
    {"buf", "proto", "a.proto", "syntax = \"proto3\";\npackage shop.v1;\nmessage Order {\n  int32 count = 1;\n  Orde\n}\n", "  Orde", "Order", "", "", ""},
};

bool wanted(const std::string& id) {
    const char* list = std::getenv("GUOI_SERVERS");
    return list && ("," + std::string(list) + ",").find("," + id + ",") != std::string::npos;
}

text::Position place_after(const text::Text& text, const std::string& words) {
    const std::size_t at = text.str().rfind(words);
    REQUIRE(at != std::string::npos);
    return text.position(at + words.size());
}

double seconds_since(std::chrono::steady_clock::time_point start) { return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count(); }

struct Visit {
    test::WindowLoop& loop;
    const Sample& sample;
    fs::path folder;
    syntax::Language language;
    Servers servers;
    text::Text text;
    std::string path;

    Visit(test::WindowLoop& l, const Sample& s, fs::path where)
        : loop(l), sample(s), folder(std::move(where)), servers(folder.string(), {[](const std::string&) {}, [] {}, {}}), text(s.text), path((folder / s.file).string()) {
        language.id = s.language;
        language.name = s.language;
    }

    bool get_ready() {
        const auto start = std::chrono::steady_clock::now();
        servers.opened(path, language, text);
        const auto rests = [this] { return servers.info(language).state != State::starting && servers.info(language).state != State::installing; };
        if (!loop.until(rests, 60)) return false;
        Info info = servers.info(language);
        if (!info.ours && !info.install.empty()) {
            std::printf("%-14s installs: %s\n", sample.id.c_str(), info.install.c_str());
            servers.install(language);
            if (!loop.until(rests, 280)) return false;
            info = servers.info(language);
            std::printf("%-14s installed after %.1f s %s\n", sample.id.c_str(), seconds_since(start), info.detail.c_str());
        }
        const auto began = std::chrono::steady_clock::now();
        if (info.state == State::asks) servers.trust_project(language);
        const bool ready = loop.until([this] { return servers.info(language).state == State::ready || servers.info(language).state == State::failed; }, 60) && servers.info(language).state == State::ready;
        std::printf("%-14s %s after %.1f s. %s %s\n", sample.id.c_str(), ready ? "ready" : "NOT ready", seconds_since(began), servers.info(language).detail.c_str(), servers.info(language).needs.c_str());
        return ready;
    }

    // Asked again until the server has read everything.
    bool suggests() {
        const auto start = std::chrono::steady_clock::now();
        std::string seen;
        bool found = false;
        while (!found && seconds_since(start) < 40) {
            std::optional<complete::Answer> answer;
            const text::Position at = place_after(text, sample.at);
            const char sign = sample.at.back() == '.' ? '.' : '\0';
            servers.suggestions()->ask({path, &language, text, at, "", sign}, [&answer](complete::Answer got) { answer = std::move(got); });
            if (!loop.until([&answer] { return answer.has_value(); }, 30)) break;
            seen.clear();
            for (const complete::Item& item : answer->items) {
                found = found || item.label.starts_with(sample.suggested);
                if (seen.size() < 100) seen += item.label + ", ";
            }
            loop.pass(0.3);
        }
        std::printf("%-14s suggestions after %.1f s: %s\n", sample.id.c_str(), seconds_since(start), seen.c_str());
        return found;
    }

    bool finds_the_problem() {
        const auto start = std::chrono::steady_clock::now();
        std::string seen;
        const bool found = loop.until([this, &seen] {
            const auto marks = servers.problems().find(path);
            seen.clear();
            if (marks == servers.problems().end()) return false;
            for (const editor::Mark& mark : marks->second) seen += "[" + mark.source + "] " + mark.message.substr(0, 90) + " | ";
            return seen.find(sample.problem) != std::string::npos;
        }, sample.problem.empty() ? 0.1 : 40);
        std::printf("%-14s problems after %.1f s: %s\n", sample.id.c_str(), seconds_since(start), seen.c_str());
        return found || sample.problem.empty();
    }

    bool explains() {
        if (sample.word.empty()) return true;
        std::optional<std::optional<Hover>> hover;
        const std::size_t bar = sample.word.find('|');
        const std::string rest = sample.word.substr(bar + 1);
        text::Position at = place_after(text, sample.word.substr(0, bar) + rest);
        at.column -= static_cast<int>(rest.size());
        servers.hover(path, at, [&hover](std::optional<Hover> answer) { hover = std::move(answer); });
        if (!loop.until([&hover] { return hover.has_value(); }, 30) || !hover->has_value()) return false;
        std::string words = (*hover)->markdown.substr(0, 160);
        std::replace(words.begin(), words.end(), '\n', ' ');
        std::printf("%-14s explains: %s\n", sample.id.c_str(), words.c_str());
        return (*hover)->markdown.find(sample.explained) != std::string::npos;
    }
};

} // namespace

TEST_CASE("the servers of the list install, start, and help" * doctest::skip()) {
    test::WindowLoop loop;
    for (const Sample& sample : kSamples) {
        if (!wanted(sample.id)) continue;
        CAPTURE(sample.id);
        CAPTURE(sample.language);
        // Not below a folder with a dot: some servers leave those out.
        const fs::path folder = fs::temp_directory_path() / "guoi-samples" / (sample.id + "-" + sample.language);
        fs::create_directories((folder / sample.file).parent_path());
        for (const auto& [name, words] : sample.others) std::ofstream(folder / name) << words;
        std::ofstream(folder / sample.file) << sample.text;
        Visit visit(loop, sample, folder);
        CHECK(visit.get_ready());
        if (visit.servers.info(visit.language).state != State::ready) continue;
        CHECK(visit.suggests());
        CHECK(visit.finds_the_problem());
        CHECK(visit.explains());
    }
}
