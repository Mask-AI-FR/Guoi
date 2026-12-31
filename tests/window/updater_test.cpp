#include "support/bad_bytes.hpp"
#include "temporary_folder.hpp"
#include "whole_window.hpp"
#include "window/layout.hpp"
#include "window/release_info.hpp"
#include "window/update_install.hpp"
#include "window/updater.hpp"

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <string>

using namespace guoi;
using namespace guoi::window;
namespace fs = std::filesystem;

namespace {

void write_file(const fs::path& path, std::string_view bytes) {
    fs::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary).write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

std::string read_file(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

const std::string kSampleReleaseJson = R"({
  "tag_name": "v0.9.0",
  "draft": false,
  "prerelease": false,
  "html_url": "https://github.com/Mask-AI-FR/Guoi/releases/tag/v0.9.0",
  "assets": [
    {"name": "guoi-0.9.0-1-x86_64.pkg.tar.zst", "size": 36000000, "browser_download_url": "https://github.com/Mask-AI-FR/Guoi/releases/download/v0.9.0/guoi-0.9.0-1-x86_64.pkg.tar.zst"},
    {"name": "guoi-0.9.0-linux-x64.tar.gz", "size": 39000000, "browser_download_url": "https://github.com/Mask-AI-FR/Guoi/releases/download/v0.9.0/guoi-0.9.0-linux-x64.tar.gz"},
    {"name": "guoi_0.9.0_amd64.deb", "size": 26000000, "browser_download_url": "https://github.com/Mask-AI-FR/Guoi/releases/download/v0.9.0/guoi_0.9.0_amd64.deb"},
    {"name": "SHA256SUMS", "size": 280, "browser_download_url": "https://github.com/Mask-AI-FR/Guoi/releases/download/v0.9.0/SHA256SUMS"}
  ]
})";

} // namespace

TEST_CASE("versions are parsed strictly and compared numerically") {
    CHECK(parse_version("0.2.0") == Version{0, 2, 0});
    CHECK(parse_version("v1.12.3") == Version{1, 12, 3});
    CHECK(written(Version{0, 10, 1}) == "0.10.1");
    CHECK(*parse_version("0.2.0") < *parse_version("0.10.0"));
    CHECK(*parse_version("0.9.9") < *parse_version("1.0.0"));
    CHECK_FALSE(parse_version("0.2").has_value());
    CHECK_FALSE(parse_version("0.2.0-rc1").has_value());
    CHECK_FALSE(parse_version("v0.2.0.1").has_value());
    CHECK_FALSE(parse_version("").has_value());
}

TEST_CASE("release JSON accepts only official Guoi release assets and ignores drafts or foreign URLs") {
    const auto parsed = parse_release(kSampleReleaseJson);
    REQUIRE(parsed.has_value());
    CHECK(parsed->version == Version{0, 9, 0});
    REQUIRE(parsed->sha256sums.has_value());
    REQUIRE(parsed->arch.has_value());
    REQUIRE(parsed->debian.has_value());
    REQUIRE(parsed->archive.has_value());
    CHECK(parsed->asset_for(InstallKind::arch)->name == "guoi-0.9.0-1-x86_64.pkg.tar.zst");
    CHECK(parsed->asset_for(InstallKind::debian)->name == "guoi_0.9.0_amd64.deb");
    CHECK(parsed->asset_for(InstallKind::archive)->name == "guoi-0.9.0-linux-x64.tar.gz");
    CHECK(parsed->asset_for(InstallKind::manual) == nullptr);

    CHECK_FALSE(parse_release(R"({"tag_name":"v0.9.0","draft":true,"assets":[]})").has_value());
    CHECK_FALSE(parse_release(R"({"tag_name":"v0.9.0","prerelease":true,"assets":[]})").has_value());

    const auto foreign = parse_release(R"({
      "tag_name": "v0.9.0",
      "html_url": "https://example.invalid/phish",
      "assets": [
        {"name": "guoi-0.9.0-linux-x64.tar.gz", "size": 1000, "browser_download_url": "https://example.invalid/guoi.tar.gz"},
        {"name": "SHA256SUMS", "size": 100, "browser_download_url": "https://example.invalid/SHA256SUMS"}
      ]
    })");
    REQUIRE(foreign.has_value());
    CHECK(foreign->page_url == "https://github.com/Mask-AI-FR/Guoi/releases/tag/v0.9.0");
    CHECK_FALSE(foreign->archive.has_value());
    CHECK_FALSE(foreign->sha256sums.has_value());
}

TEST_CASE("SHA256SUMS lookup validates hex digests and archive listings reject path traversal") {
    const std::string sums =
        std::string("ABCDEF") + std::string(58, 'a') + "  guoi-0.9.0-linux-x64.tar.gz\n"
        + std::string(64, '1') + " *./guoi_0.9.0_amd64.deb\n"
        + "not-a-valid-hash  guoi-0.9.0-1-x86_64.pkg.tar.zst\n";
    CHECK(sha256_for(sums, "guoi-0.9.0-linux-x64.tar.gz") == "abcdef" + std::string(58, 'a'));
    CHECK(sha256_for(sums, "guoi_0.9.0_amd64.deb") == std::string(64, '1'));
    CHECK_FALSE(sha256_for(sums, "guoi-0.9.0-1-x86_64.pkg.tar.zst").has_value());
    CHECK_FALSE(sha256_for(sums, "missing.tar.gz").has_value());

    CHECK(are_safe_archive_names("guoi-0.9.0/bin/guoi\nguoi-0.9.0/lib/guoi/libbamboo.so\n"));
    CHECK_FALSE(are_safe_archive_names("/usr/bin/guoi\n"));
    CHECK_FALSE(are_safe_archive_names("guoi-0.9.0/../../etc/passwd\n"));
}

TEST_CASE("spoiled release descriptions and checksums never crash") {
    const test::BadBytes from{
        .examples = {kSampleReleaseJson, "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef  guoi.tar.gz\n", "v0.2.0", ""},
        .pieces = {"\"tag_name\":", "\"assets\":", "\"browser_download_url\":", "https://github.com/Mask-AI-FR/Guoi/releases/download/", "../", "v0.9.0"},
        .rounds = 800};
    test::with_bad_bytes(from, [](std::string_view bytes, test::Chance&) {
        static_cast<void>(parse_version(bytes));
        static_cast<void>(parse_release(bytes));
        static_cast<void>(sha256_for(bytes, "guoi-0.9.0-linux-x64.tar.gz"));
        static_cast<void>(are_safe_archive_names(bytes));
    });
}

TEST_CASE("archive self-install swaps only Guoi files and refuses escaping symlinks") {
    const test::TemporaryFolder temp;
    const fs::path prefix = fs::path(temp.path()) / "local";
    write_file(prefix / "bin/guoi", "old-binary");
    write_file(prefix / "bin/other", "keep-me");
    write_file(prefix / "lib/guoi/libbamboo.so", "old-lib");
    write_file(prefix / "share/guoi/NOTICE", "old-notice");
    write_file(prefix / "share/other/data.txt", "keep-this-too");

    const fs::path unpacked = fs::path(temp.path()) / "new";
    write_file(unpacked / "bin/guoi", "new-binary");
    write_file(unpacked / "lib/guoi/libbamboo.so", "new-lib");
    write_file(unpacked / "share/guoi/NOTICE", "new-notice");
    write_file(unpacked / "share/applications/guoi.desktop", "[Desktop Entry]\n");

    const auto ok = install_archive_tree(unpacked, prefix);
    REQUIRE(ok);
    CHECK(read_file(prefix / "bin/guoi") == "new-binary");
    CHECK(read_file(prefix / "lib/guoi/libbamboo.so") == "new-lib");
    CHECK(read_file(prefix / "share/guoi/NOTICE") == "new-notice");
    CHECK(read_file(prefix / "share/applications/guoi.desktop") == "[Desktop Entry]\n");
    CHECK(read_file(prefix / "bin/other") == "keep-me");
    CHECK(read_file(prefix / "share/other/data.txt") == "keep-this-too");

    // A symlink escaping the unpacked tree is rejected without touching the install.
    const fs::path bad = fs::path(temp.path()) / "bad";
    write_file(bad / "bin/guoi", "evil");
    write_file(bad / "lib/guoi/libbamboo.so", "evil");
    write_file(bad / "share/guoi/NOTICE", "evil");
    fs::create_symlink("/etc/passwd", bad / "share/guoi/escape");
    CHECK_FALSE(install_archive_tree(bad, prefix));
    CHECK(read_file(prefix / "bin/guoi") == "new-binary");
}

TEST_CASE("a newer GitHub release shows the Update button in the title bar and installs cleanly") {
    test::WholeWindow window({{"main.py", "print(1)\n"}});
    if (!window.works()) return;

    int installed = 0;
    int restarted = 0;
    Updater::Hooks hooks;
    hooks.current_version = "0.2.0";
    hooks.fetch = [] { return ReleaseCheck{parse_release(kSampleReleaseJson), {}}; };
    hooks.detect = [] { return InstallKind::archive; };
    hooks.install = [&installed](const InstallRequest&, const platform::Cancel&, const std::function<void(const std::string&)>& step) {
        step("Downloading 20 of 39 MB");
        ++installed;
        return InstallOutcome{InstallOutcome::Status::done, {}};
    };
    hooks.restart = [&restarted] { ++restarted; };
    window.window().updater().override_hooks(std::move(hooks));

    CHECK_FALSE(window.shows("Update to 0.9.0"));
    window.window().updater().check(true);
    window.settle();
    REQUIRE(window.shows("Update to 0.9.0"));
    // The Update button sits cleanly between the search box and Run without overlapping either.
    const bamboo::Rect search = window.stage().place_of("Find a file, some text, a command");
    const bamboo::Rect update = window.stage().place_of("Update to 0.9.0");
    const bamboo::Rect run = window.stage().place_of("Run");
    CHECK(search.x + search.w < update.x);
    CHECK(update.x + update.w < run.x);

    REQUIRE(window.click("Update to 0.9.0"));
    CHECK(installed == 1);
    REQUIRE(window.shows("Restart to update"));

    REQUIRE(window.click("Restart to update"));
    CHECK(restarted == 1);
}

TEST_CASE("manual installs offer the GitHub download page, and terminal fallback finishes cleanly") {
    test::WholeWindow window({{"main.py", "print(1)\n"}});
    if (!window.works()) return;

    std::string opened_url;
    Updater::Hooks manual;
    manual.current_version = "0.2.0";
    manual.fetch = [] { return ReleaseCheck{parse_release(kSampleReleaseJson), {}}; };
    manual.detect = [] { return InstallKind::manual; };
    manual.open_url = [&opened_url](const std::string& url) { opened_url = url; };
    window.window().updater().override_hooks(std::move(manual));

    window.window().updater().check(false);
    window.settle();
    REQUIRE(window.click("Update to 0.9.0"));
    REQUIRE(window.shows("Open download page"));
    REQUIRE(window.click("Open download page"));
    CHECK(opened_url == "https://github.com/Mask-AI-FR/Guoi/releases/tag/v0.9.0");

    // Terminal fallback flow: needs_terminal -> terminal_ended(0) -> ready.
    std::string terminal_cmd;
    Updater::Hooks arch;
    arch.detect = [] { return InstallKind::arch; };
    arch.run_in_terminal = [&terminal_cmd](const std::string& cmd) { terminal_cmd = cmd; };
    arch.install = [](const InstallRequest&, const platform::Cancel&, const std::function<void(const std::string&)>&) {
        return InstallOutcome{InstallOutcome::Status::needs_terminal, "sudo pacman -U -- '/tmp/guoi.pkg.tar.zst'", {}};
    };
    window.window().updater().override_hooks(std::move(arch));

    // Re-check cleanly against the arch mock.
    window.window().updater().check(true);
    window.settle();
    REQUIRE(window.click("Update to 0.9.0"));
    CHECK(terminal_cmd == "sudo pacman -U -- '/tmp/guoi.pkg.tar.zst'");
    CHECK(window.window().updater().state() == Updater::State::in_terminal);
    window.window().updater().terminal_ended(0);
    window.settle();
    CHECK(window.window().updater().state() == Updater::State::ready);
    CHECK(window.shows("Restart to update"));
}

TEST_CASE("Settings shows the Updates section and toggles automatic checks") {
    test::WholeWindow window({{"main.py", "print(1)\n"}});
    if (!window.works()) return;

    window.press(',', keys::kCtrl);
    window.press(keys::kHome);
    REQUIRE(window.click("Updates"));
    REQUIRE(window.shows("Check for updates"));
    REQUIRE(settings::current().check_updates);
    REQUIRE(window.click("Check GitHub for new versions automatically"));
    CHECK_FALSE(settings::current().check_updates);
}
