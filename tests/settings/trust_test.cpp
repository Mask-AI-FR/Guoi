// The list of folders somebody trusts. Smart help and Git both ask it.
#include "settings/trust.hpp"

#include "own_folder.hpp"

using namespace guoi;
namespace fs = std::filesystem;

TEST_CASE("nobody is trusted before a yes, and then everything inside that folder is") {
    const test::OwnFolder own;
    const fs::path shop = own.path() / "shop";
    CHECK_FALSE(settings::is_trusted(shop));
    REQUIRE(settings::trust(shop));
    CHECK(settings::is_trusted(shop));
    CHECK(settings::is_trusted(shop / "cakes"));
    CHECK_FALSE(settings::is_trusted(own.path()));
    CHECK_FALSE(settings::is_trusted(own.path() / "shop-of-a-stranger")); // "shop" is only the start of its name
}

TEST_CASE("the folder itself is trusted, not a link that may lead elsewhere tomorrow") {
    const test::OwnFolder own;
    fs::create_directories(own.path() / "mine");
    fs::create_directories(own.path() / "theirs");
    const fs::path link = own.path() / "shop";
    fs::create_directory_symlink(own.path() / "mine", link);
    REQUIRE(settings::trust(link));
    CHECK(settings::is_trusted(own.path() / "mine"));
    CHECK(settings::is_trusted(link));
    fs::remove(link);
    fs::create_directory_symlink(own.path() / "theirs", link);
    CHECK_FALSE(settings::is_trusted(link));
}

TEST_CASE("a list that cannot be read trusts nobody, and the next yes counts again") {
    const test::OwnFolder own;
    const std::string list = (own.path() / "data/guoi/trusted_folders.json").string();
    REQUIRE(settings::trust(own.path() / "shop"));
    REQUIRE(own.get(list).find("shop") != std::string::npos);
    for (const char* broken : {"", "{\"folders\": [\"/", "{\"folders\": \"/\"}", "[\"/\"]", "{\"folders\": [\"\", \".\", 7, null]}"}) {
        CAPTURE(broken);
        own.put(list, broken);
        CHECK_FALSE(settings::is_trusted(own.path() / "shop"));
    }
    REQUIRE(settings::trust(own.path() / "shop"));
    CHECK(settings::is_trusted(own.path() / "shop"));
}

TEST_CASE("each new yes is counted, and one that could not be written down is none") {
    const test::OwnFolder own;
    const int before = settings::yes_count();
    REQUIRE(settings::trust(own.path() / "shop"));
    CHECK(settings::yes_count() == before + 1);
    REQUIRE(settings::trust(own.path() / "shop/cakes")); // it was trusted already
    CHECK(settings::yes_count() == before + 1);

    fs::remove_all(own.path() / "data/guoi");
    own.put((own.path() / "data/guoi").string(), "a file stands where the folder should be");
    const auto done = settings::trust(own.path() / "shop");
    CHECK_FALSE(done);
    CHECK_FALSE(done.reason().empty());
    CHECK_FALSE(settings::is_trusted(own.path() / "shop"));
    CHECK(settings::yes_count() == before + 1);
}

TEST_CASE("the home folder, and what it is in, holds everything somebody has") {
    const fs::path home = platform::home_folder();
    CHECK(settings::holds_home(home));
    CHECK(settings::holds_home(home.parent_path()));
    CHECK(settings::holds_home("/"));
    CHECK_FALSE(settings::holds_home(home / "shop"));
}
