// A language server that behaves as badly as the test wants. It is a Python
// script, written into the test's own folder.
#pragma once

#include "platform/process.hpp"

#include <unistd.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

namespace guoi::test {

// Its hover answers with the text it knows, so a test sees what it was told.
inline constexpr const char* kFakeServer = R"py(
import json, os, sys, threading, time

mode = sys.argv[1]
out = sys.stdout.buffer
lock = threading.Lock()
texts, asked, given, projects, early = {}, [], {}, [], set()

def write(raw):
    with lock:
        if mode == "pieces":
            for i in range(0, len(raw), 7):
                out.write(raw[i:i + 7]); out.flush()
        else:
            out.write(raw); out.flush()

def send(value):
    body = json.dumps(dict(value, jsonrpc="2.0")).encode()
    write(b"Content-Length: %d\r\n\r\n" % len(body) + body)

def answer(id, result): send({"id": id, "result": result})
def tell(method, params): send({"method": method, "params": params})
def ask(id, method, params): send({"id": id, "method": method, "params": params})

def read():
    length = 0
    while True:
        line = sys.stdin.buffer.readline()
        if not line: os._exit(0)
        line = line.strip().lower()
        if not line: break
        if line.startswith(b"content-length:"): length = int(line[15:])
    return json.loads(sys.stdin.buffer.read(length))

def offset(text, place):
    lines = text.split("\n")
    before = lines[place["line"]].encode("utf-16-le")[:place["character"] * 2].decode("utf-16-le")
    return sum(len(l) + 1 for l in lines[:place["line"]]) + len(before)

def change(uri, changes):
    for c in changes:
        if "range" not in c: texts[uri] = c["text"]; continue
        old = texts[uri]
        texts[uri] = old[:offset(old, c["range"]["start"])] + c["text"] + old[offset(old, c["range"]["end"]):]

abilities = {
    "textDocumentSync": {"openClose": True, "change": 1 if mode == "whole" else 2, "save": True},
    "completionProvider": {"triggerCharacters": [".", "::", ":"], "resolveProvider": True},
    "hoverProvider": True, "definitionProvider": {}, "renameProvider": {"prepareProvider": True},
    "signatureHelpProvider": {"triggerCharacters": ["(", ","]},
}
if mode == "clever": abilities.update({"referencesProvider": True, "documentFormattingProvider": True})
if mode == "folders": abilities["workspace"] = {"workspaceFolders": {"supported": True, "changeNotifications": True}}
if mode in ("wait", "both", "later", "twice"): abilities["diagnosticProvider"] = {"identifier": "fake", "interFileDependencies": True, "workspaceDiagnostics": False}

said = {"wordy": "This is a word, but the price of a loaf has to be a number that is above zero and below ten",
        "unseen": "bread" + 12 * " \u200b\u200b\u200b\u200b"}.get(mode, "bad")
def bad_lines(uri, word):
    return [{"range": {"start": {"line": n, "character": 0}, "end": {"line": n, "character": len(w)}}, "message": said, "severity": 1}
            for n, w in enumerate(texts[uri].split("\n")) if w == word]

# "twice": its answer and its compiler tell the same, each in its own words.
def in_words(lines, source, words):
    return [dict(line, code="E1", source=source, message=words) for line in lines] if mode == "twice" else lines

# "clever": it knows the words of its files, and nothing about any language.
def word_at(text, place):
    lines = text.split("\n")
    line, at = lines[place["line"]], place["character"]
    begin = end = at
    while begin > 0 and (line[begin - 1].isalnum() or line[begin - 1] == "_"): begin -= 1
    while end < len(line) and (line[end].isalnum() or line[end] == "_"): end += 1
    return line[begin:end], {"start": {"line": place["line"], "character": begin}, "end": {"line": place["line"], "character": end}}

def places_of(word):
    out = []
    for uri, text in sorted(texts.items()):
        for n, line in enumerate(text.split("\n")):
            at = -1
            while (at := line.find(word, at + 1)) >= 0:
                if word_at(text, {"line": n, "character": at})[0] == word:
                    out.append({"uri": uri, "range": {"start": {"line": n, "character": at}, "end": {"line": n, "character": at + len(word)}}})
    return out

def help(method, id, p):
    text = texts.get(p["textDocument"]["uri"], "")
    word, range = word_at(text, p["position"]) if "position" in p else ("", None)
    if method == "textDocument/hover":
        if not word or range["end"] == p["position"]: return answer(id, None) # strict, as clangd is
        return answer(id, {"contents": {"kind": "markdown", "value": "```python\ndef %s(count: int) -> int\n```\n---\nWhat **%s** is for." % (word, word)}, "range": range})
    if method == "textDocument/definition":
        defined = [p for p in places_of(word) if texts[p["uri"]].split("\n")[p["range"]["start"]["line"]].startswith("def " + word)]
        return answer(id, defined)
    if method == "textDocument/references": return answer(id, places_of(word) if word else [])
    if method == "textDocument/prepareRename": return answer(id, range if word and word != "def" else None)
    if method == "textDocument/rename":
        if p["newName"] == "late": time.sleep(0.2)
        if p["newName"] == "def": return send({"id": id, "error": {"code": -32600, "message": "def is a keyword"}})
        changes = {}
        for place in places_of(word): changes.setdefault(place["uri"], []).append({"range": place["range"], "newText": p["newName"]})
        return answer(id, {"changes": changes})
    if method == "textDocument/formatting":
        lines = text.split("\n")
        return answer(id, [{"range": {"start": {"line": n, "character": len(l.rstrip())}, "end": {"line": n, "character": len(l)}}, "newText": ""}
                           for n, l in enumerate(lines) if l != l.rstrip()])
    if method == "textDocument/signatureHelp":
        before = text[:offset(text, p["position"])]
        inside = before[before.rfind("(") + 1:]
        if "(" not in before or ")" in inside: return answer(id, None)
        return answer(id, {"signatures": [{"label": "price(count: int, tax: int)", "documentation": "What it costs.",
                                           "parameters": [{"label": "count: int"}, {"label": "tax: int", "documentation": "A part of the price."}]}], "activeParameter": inside.count(",")})
    answer(id, None)

def nonsense():
    write(b"Hello, I am a server!\n")
    write(b"Content-Length: 9\r\n\r\n{\"broken\"")
    send({"id": 99999, "result": "nobody asked"})
    send({"id": "text", "result": 1})
    send({"method": 7})
    write(b"Content-Length: 4\r\n\r\nnull")
    write(b"Content-Length: 2\r\n\r\n[]")
    tell("textDocument/publishDiagnostics", {"uri": 5, "diagnostics": "no"})
    tell("textDocument/publishDiagnostics", None)
    tell("$/progress", {"token": {}, "value": 3})

def handle(m):
    method, id, p = m.get("method"), m.get("id"), m.get("params")
    if method is None:
        if mode == "folders" and str(id).startswith("for "): return answer(int(id[4:]), {"contents": " ".join(m["result"][0])})
        given[id] = m.get("result", m.get("error")); return
    uri = (p or {}).get("textDocument", {}).get("uri") if isinstance(p, dict) else None
    if method == "initialize":
        if mode == "silent": return
        if mode == "never": sys.stderr.write("No config found.\nfatal: cannot start\n"); sys.stderr.flush(); os._exit(3)
        given["experimental"] = p["capabilities"].get("experimental", {})
        given["nice"] = os.getpriority(os.PRIO_PROCESS, 0)
        given["no reports"] = os.environ.get("DOTNET_CLI_TELEMETRY_OPTOUT")
        projects.extend(f["uri"] for f in p["workspaceFolders"] or [])
        if mode == "folders": time.sleep(0.2) # it has a lot to read first
        answer(id, {"capabilities": abilities})
    elif method == "initialized":
        if mode == "nonsense": nonsense()
        if mode == "asks":
            ask(1, "workspace/configuration", {"items": [{"section": "a.b"}, {"section": "zzz"}, {}]})
            ask(2, "client/registerCapability", {"registrations": [{"id": "w", "method": "workspace/didChangeWatchedFiles",
                "registerOptions": {"watchers": [{"globPattern": "**/*.txt"}]}}]})
            ask(3, "made/up", {})
            ask(4, "window/workDoneProgress/create", {"token": 1})
            ask(5, "workspace/workspaceFolders", None)
            ask(6, "window/showMessageRequest", {"type": 1, "message": "?", "actions": [{"title": "Yes"}]})
        if mode == "complains": tell("window/showMessage", {"type": 1, "message": "The project file is broken."})
        if mode == "unwell" and given["experimental"].get("serverStatusNotification"):
            tell("experimental/serverStatus", {"health": "warning", "quiescent": True, "message": "A part of the language is missing.\nInstall it."})
        if mode == "busy":
            tell("$/progress", {"token": 1, "value": {"kind": "begin", "title": "Loading", "percentage": 0}})
            tell("$/progress", {"token": 1, "value": {"kind": "report", "message": "packages", "percentage": 40}})
    elif method == "textDocument/didOpen":
        texts[uri] = p["textDocument"]["text"]
        if not any(uri.startswith(f + "/") for f in projects): early.add(uri)
        if mode != "wait": tell("textDocument/publishDiagnostics", {"uri": uri, "version": p["textDocument"]["version"], "diagnostics": in_words(bad_lines(uri, "wrong"), "compiler", "mismatched types")})
    elif method == "textDocument/diagnostic":
        given["questions"] = given.get("questions", 0) + 1
        if mode == "later" and given["questions"] == 1: return send({"id": id, "error": {"code": -32802, "message": "busy", "data": {"retriggerRequest": True}}})
        answer(id, {"kind": "full", "items": in_words(bad_lines(uri, "wrong" if mode in ("wait", "twice") else "odd"), "fake", "a number is wanted here")})
    elif method == "textDocument/didChange":
        change(uri, p["contentChanges"])
        if mode == "unwell": tell("experimental/serverStatus", {"health": "ok", "quiescent": True})
    elif method == "textDocument/didClose": texts.pop(uri, None)
    elif mode == "clever" and method.startswith("textDocument/") and id is not None: help(method, id, p)
    elif method == "textDocument/hover":
        if mode == "dies": sys.stderr.write("out of luck\n"); sys.stderr.flush(); os._exit(1)
        if mode == "deaf": return
        if mode == "folders": # it asks for the settings of each folder, as Pyright does
            mine = [f for f in projects if uri.startswith(f + "/")]
            if not mine or uri in early: return answer(id, {"contents": "opened before its project" if mine else "no project"})
            return ask("for %d" % id, "workspace/configuration", {"items": [{"scopeUri": max(mine, key=len), "section": "tool.paths"}]})
        if mode == "refuses": return send({"id": id, "error": {"code": -32603, "message": "no"}})
        if mode == "swapped" and not asked: asked.append(id); return
        answer(id, {"contents": texts.get(uri, "closed")})
        if mode == "swapped" and asked: answer(asked[0], {"contents": "the first one"})
    elif method == "test/given": answer(id, given)
    elif method == "workspace/didChangeWatchedFiles": given["changed"] = p
    elif method == "workspace/didChangeConfiguration": given["settings"] = p
    elif method == "workspace/didChangeWorkspaceFolders": projects.extend(f["uri"] for f in p["event"]["added"])
    elif method == "test/edit":
        ask(50, "workspace/applyEdit", {"edit": p}); answer(id, None)
    elif method == "exit": os._exit(0)
    elif method == "shutdown" and mode != "stubborn": answer(id, None)
    elif id is not None: answer(id, None)

while True: handle(read())
)py";

class FakeServer {
public:
    FakeServer() : m_folder(std::filesystem::temp_directory_path() / ("guoi-lsp-test-" + std::to_string(::getpid()))) {
        std::filesystem::create_directories(m_folder);
        std::ofstream(m_folder / "server.py") << kFakeServer;
    }
    ~FakeServer() {
        std::error_code error; // a leftover in /tmp does no harm
        std::filesystem::remove_all(m_folder, error);
    }
    FakeServer(const FakeServer&) = delete;
    FakeServer& operator=(const FakeServer&) = delete;

    [[nodiscard]] static bool possible() { return !platform::find_program("python3").empty(); }
    [[nodiscard]] std::vector<std::string> words(const std::string& mode) const { return {"python3", "-I", "-S", (m_folder / "server.py").string(), mode}; }
    [[nodiscard]] std::string folder() const { return m_folder.string(); }

private:
    std::filesystem::path m_folder;
};

} // namespace guoi::test
