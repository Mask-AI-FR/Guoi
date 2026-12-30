# Everything Guoi downloads to build itself: exact versions, checked by their
# fingerprint. A different file at the same address stops the build.

set(GUOI_BAMBOUI_COMMIT ed4e36505c735b7d640155195ebb3940209cd64a)
set(GUOI_BAMBOUI_URL "https://github.com/Scrakk-Team/bamboui/archive/${GUOI_BAMBOUI_COMMIT}.tar.gz")
set(GUOI_BAMBOUI_SHA256 65e124e95cba1d1446ec3a78ca1825ccbccd18d9203fa531007acd53efa5f6cc)

# What bamboui itself is made of. It would download these without checking them.
set(GUOI_DAWN_TAG v20261104.212356)
set(GUOI_DAWN_URL "https://github.com/google/dawn/releases/download/${GUOI_DAWN_TAG}/Dawn-5d740418dea3c204d82fc369305bd5f8c76f1d49-ubuntu-latest-Release.tar.gz")
set(GUOI_DAWN_SHA256 85c339f9803efa9fc2bea90c012942941ca2f714561a8b56cc03135223ed6683)
set(GUOI_GLFW_URL "https://github.com/glfw/glfw/archive/refs/tags/3.4.zip")
set(GUOI_GLFW_SHA256 a133ddc3d3c66143eba9035621db8e0bcf34dba1ee9514a9e23e96afd39fd57a)
set(GUOI_FREETYPE_URL "https://github.com/freetype/freetype/archive/refs/tags/VER-2-13-2.tar.gz")
set(GUOI_FREETYPE_SHA256 427201f5d5151670d05c1f5b45bef5dda1f2e7dd971ef54f0feaaa7ffd2ab90c)
set(GUOI_HARFBUZZ_URL "https://github.com/harfbuzz/harfbuzz/releases/download/8.5.0/harfbuzz-8.5.0.tar.xz")
set(GUOI_HARFBUZZ_SHA256 77e4f7f98f3d86bf8788b53e6832fb96279956e1c3961988ea3d4b7ca41ddc27)
set(GUOI_BAMBOUI_CPP_PARSER_URL "https://github.com/tree-sitter/tree-sitter-cpp/archive/refs/tags/v0.23.4.tar.gz")
set(GUOI_BAMBOUI_CPP_PARSER_SHA256 7a2c55afe3028f4105f25762ea58cc16537d1f5a1dcd9cca90410b3cd5d46051)

# Licence texts that are not in the archives above: name, address, fingerprint.
set(GUOI_LICENCE_TEXTS
    "dawn|https://raw.githubusercontent.com/google/dawn/5d740418dea3c204d82fc369305bd5f8c76f1d49/LICENSE|1c43dfd13b306e5bac47839ea90cd1882249a75c92963ade400d4c1165e42228"
    "icu|https://raw.githubusercontent.com/unicode-org/icu/release-74-2/LICENSE|17510cf7a58b4879b887ec05a45d72cf1b73544dd9ec7e72f20110ed104229ee"
    "inter|https://raw.githubusercontent.com/rsms/inter/v4.0/LICENSE.txt|262481e844521b326f5ecd053e59b98c8b2da78c8ee1bdbb6e8174305e54935a")

set(GUOI_TREE_SITTER_VERSION 0.25.10)
set(GUOI_TREE_SITTER_URL "https://github.com/tree-sitter/tree-sitter/archive/refs/tags/v${GUOI_TREE_SITTER_VERSION}.tar.gz")
set(GUOI_TREE_SITTER_SHA256 ad5040537537012b16ef6e1210a572b927c7cdc2b99d1ee88d44a7dcdc3ff44c)

set(GUOI_FILE_ICONS_VERSION 5.41.0)
set(GUOI_FILE_ICONS_URL "https://registry.npmjs.org/material-icon-theme/-/material-icon-theme-${GUOI_FILE_ICONS_VERSION}.tgz")
set(GUOI_FILE_ICONS_SHA256 4cea1bd14637a465c01c1dcc11ffdf2b953de73e30d5e3215c3e828e0218bf6f)

set(GUOI_DOCTEST_VERSION 2.5.3)
set(GUOI_DOCTEST_URL "https://raw.githubusercontent.com/doctest/doctest/v${GUOI_DOCTEST_VERSION}/doctest/doctest.h")
set(GUOI_DOCTEST_SHA256 cfd518a3ef90f67e1f3ba514df23fb3627437de1a2feeba78cf5062a40021421)
