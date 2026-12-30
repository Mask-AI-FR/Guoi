// Smart help finds errors and suggests names, but it has to be fetched, and a
// new user does not know that. One quiet message says so when somebody begins to
// write in a language: once for each, and one in a window at most.
#pragma once

namespace guoi::lsp {
class Servers;
}

namespace guoi::window {

class TextFile;

class Invitation {
public:
    // Somebody typed in this text. Who only reads needs no help with writing.
    void typed(lsp::Servers& servers, const TextFile& file);

private:
    bool m_said = false;
};

} // namespace guoi::window
