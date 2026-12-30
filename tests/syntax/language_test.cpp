#include "syntax/language.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <set>
#include <string>

using namespace guoi::syntax;

TEST_CASE("a file name says which language it is") {
    CHECK(language_for("a/main.py").id == "python");
    CHECK(language_for("App.TSX").id == "typescriptreact");
    CHECK(language_for("types.d.ts").id == "typescript");
    CHECK(language_for("Dockerfile").id == "dockerfile");
    CHECK(language_for("Dockerfile.dev").id == "dockerfile");
    CHECK(language_for(".env.local").id == "dotenv");
    CHECK(language_for("CMakeLists.txt").id == "cmake");
    CHECK(language_for("notes.txt").id == "plaintext");
    CHECK(language_for("dev-requirements.txt").id == "pip-requirements");
    CHECK(language_for(".gitignore").id == "ignore");
    CHECK(language_for(".husky/pre-commit").id == "shellscript");
    CHECK(language_for("prices.test.ts.snap").id == "javascript");
    CHECK(language_for("no-ending").id == "plaintext");
    CHECK(language_for("").id == "plaintext");
}

TEST_CASE("a copy to start from is read like the file it becomes") {
    CHECK(language_for("config.yaml.example").id == "yaml");
    CHECK(language_for("Makefile.in").id == "makefile");
    CHECK(language_for("page.html.j2").id == "html");
    CHECK(language_for("deploy.yml.erb").id == "yaml");
    CHECK(language_for("env.ctmpl").id == "dotenv");
    CHECK(language_for("page.hbs").id == "html");
    CHECK(language_for("page.tsx.hbs").id == "typescriptreact");
    CHECK(language_for("list.erb").id == "html");
    CHECK(language_for("notes.example").id == "plaintext");
}

TEST_CASE("without a telling name, the first line decides") {
    CHECK(language_for("run", "#!/bin/sh").id == "shellscript");
    CHECK(language_for("run", "#!/usr/bin/env python3").id == "python");
    CHECK(language_for("run", "#! /usr/bin/env -S python3.12 -u").id == "python");
    CHECK(language_for("page", "<!DOCTYPE html>").id == "html");
    CHECK(language_for("run", "#!").id == "plaintext");
    CHECK(language_for("run", "#!/").id == "plaintext");
    CHECK(language_for("config.guess", "#! /bin/sh").id == "shellscript");
    CHECK(language_for("change", "diff --git a/x b/x").id == "diff");
    // What tells two languages with one ending apart says nothing alone.
    CHECK(language_for("notes", "% of all bread").id == "plaintext");
    CHECK(language_for("view.m", "function y = f(x)").id == "matlab");
    CHECK(language_for("view.m", "#import <Foundation/Foundation.h>").id == "objective-c");
    CHECK(language_for("scale.cl", "__kernel void scale() {}").id == "opencl");
    CHECK(language_for("scale.cl", "(defun scale ())").id == "lisp");
}

TEST_CASE("a folder around a file can say what is in it") {
    CHECK(language_for("shop.conf").id == "conf");
    CHECK(language_for("/etc/nginx/conf.d/shop.conf").id == "nginx");
    CHECK(language_for("docker/shop-nginx.conf").id == "nginx");
    CHECK(language_for("/etc/nginx/a/b/c/shop.conf").id == "conf"); // too far away
    CHECK(language_for("/etc/nginx/sites-enabled/shop").id == "nginx");
    CHECK(language_for("httpd/conf/shop.conf").id == "apacheconf");
    CHECK(language_for("nginx/README.md").id == "markdown");
    CHECK(language_for(".config/i3/config").id == "commands");
    CHECK(language_for(".git/config").id == "conf");
    // What is written in the file says more than its folder.
    CHECK(language_for("shop.conf", "server {").id == "nginx");
    CHECK(language_for("nginx/shop.conf", "<VirtualHost *:80>").id == "apacheconf");
}

TEST_CASE("the list of languages is complete and says nothing twice") {
    REQUIRE(languages().size() > 70);
    std::set<std::string> ids;
    for (const Language& language : languages()) {
        CAPTURE(language.id);
        CHECK(ids.insert(language.id).second);
        CHECK_FALSE(language.name.empty());
        CHECK(&language_by_id(language.id) == &language);
        const bool can_be_found = !language.endings.empty() || !language.file_names.empty() || !language.programs.empty();
        CHECK(can_be_found);
        CHECK(language.block_open.empty() == language.block_close.empty());
        CHECK(language.indent > 0);
        for (const std::string& word : language.defines) {
            CAPTURE(word);
            const std::string plain = word.starts_with('^') ? word.substr(1) : word;
            CHECK(std::ranges::find(language.keywords, plain) != language.keywords.end());
        }
    }
    CHECK(language_by_id("no such language").id == "plaintext");
}
