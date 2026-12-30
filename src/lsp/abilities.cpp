#include "lsp/abilities.hpp"

namespace guoi::lsp {

namespace {

using json::Value;

constexpr int kLastSuggestionKind = 25;

Value formats() { return Value::array({"markdown", "plaintext"}); }

Value suggestion_abilities() {
    Value kinds = Value(json::Array{});
    for (int kind = 1; kind <= kLastSuggestionKind; ++kind) kinds.push(kind);
    return Value::object({
        {"completionItem", Value::object({{"snippetSupport", true},
                                          {"documentationFormat", formats()},
                                          {"deprecatedSupport", true},
                                          {"preselectSupport", true},
                                          {"tagSupport", Value::object({{"valueSet", Value::array({1})}})},
                                          {"labelDetailsSupport", true},
                                          {"resolveSupport", Value::object({{"properties", Value::array({"documentation", "detail", "additionalTextEdits"})}})}})},
        {"completionItemKind", Value::object({{"valueSet", kinds}})},
        {"completionList", Value::object({{"itemDefaults", Value::array({"editRange", "insertTextFormat", "data"})}})},
        {"contextSupport", true},
    });
}

Value file_abilities() {
    return Value::object({
        {"synchronization", Value::object({{"didSave", true}})},
        {"completion", suggestion_abilities()},
        {"hover", Value::object({{"contentFormat", formats()}})},
        {"signatureHelp", Value::object({{"contextSupport", true},
                                         {"signatureInformation", Value::object({{"documentationFormat", formats()},
                                                                                 {"activeParameterSupport", true},
                                                                                 {"parameterInformation", Value::object({{"labelOffsetSupport", true}})}})}})},
        {"definition", Value::object({{"linkSupport", true}})},
        {"references", Value(json::Object{})},
        {"rename", Value::object({{"prepareSupport", true}, {"prepareSupportDefaultBehavior", 1}})},
        {"formatting", Value(json::Object{})},
        {"diagnostic", Value::object({{"dynamicRegistration", false}, {"relatedDocumentSupport", false}, {"relatedInformation", true}})},
        {"publishDiagnostics", Value::object({{"versionSupport", true}, {"relatedInformation", true}, {"tagSupport", Value::object({{"valueSet", Value::array({1, 2})}})}})},
    });
}

// "true", or an object with details: both mean yes.
bool yes(const Value& ability) { return ability.as_bool() || ability.is_object(); }

std::string signs(const Value& list) {
    std::string out;
    for (const Value& sign : list.items()) {
        // Signs of several letters or outside ASCII are not used by any server we know.
        if (sign.as_string().size() == 1) out += sign.as_string();
    }
    return out;
}

void read_sync(const Value& sync, Abilities& out) {
    const std::int64_t kind = sync.is_object() ? sync["change"].as_int() : sync.as_int();
    out.sync = kind == 2 ? Abilities::Sync::small_edits : kind == 1 ? Abilities::Sync::whole_text : Abilities::Sync::none;
    out.save = yes(sync["save"]);
    out.save_with_text = sync["save"]["includeText"].as_bool();
}

} // namespace

json::Value our_abilities() {
    return Value::object({
        {"general", Value::object({{"positionEncodings", Value::array({"utf-8", "utf-16"})}})},
        {"textDocument", file_abilities()},
        {"workspace", Value::object({{"applyEdit", true},
                                     // No "resourceOperations": files are not made, moved or deleted for a server.
                                     {"workspaceEdit", Value::object({{"documentChanges", true}, {"resourceOperations", Value(json::Array{})}})},
                                     {"configuration", true},
                                     {"diagnostics", Value::object({{"refreshSupport", true}})},
                                     {"didChangeConfiguration", Value::object({{"dynamicRegistration", true}})},
                                     {"didChangeWatchedFiles", Value::object({{"dynamicRegistration", true}, {"relativePatternSupport", true}})},
                                     {"workspaceFolders", true}})},
        {"window", Value::object({{"workDoneProgress", true}})},
        {"experimental", Value::object({{"serverStatusNotification", true}})}, // rust-analyzer: see Client::take_health
    });
}

Abilities read_abilities(const json::Value& answer) {
    const Value& given = answer["capabilities"];
    Abilities out;
    if (given["positionEncoding"].as_string() == "utf-8") out.units = Units::bytes;
    read_sync(given["textDocumentSync"], out);
    const Value& suggestions = given["completionProvider"];
    out.suggestions = yes(suggestions);
    out.more_about_suggestions = suggestions["resolveProvider"].as_bool();
    out.suggestion_signs = signs(suggestions["triggerCharacters"]);
    out.explains = yes(given["hoverProvider"]);
    out.arguments = yes(given["signatureHelpProvider"]);
    out.argument_signs = signs(given["signatureHelpProvider"]["triggerCharacters"]) + signs(given["signatureHelpProvider"]["retriggerCharacters"]);
    out.definition = yes(given["definitionProvider"]);
    out.uses = yes(given["referencesProvider"]);
    out.rename = yes(given["renameProvider"]);
    out.rename_check = given["renameProvider"]["prepareProvider"].as_bool();
    out.format = yes(given["documentFormattingProvider"]);
    const Value& problems = given["diagnosticProvider"];
    out.problems_on_request = problems.is_object();
    out.problems_name = problems["identifier"].as_string();
    out.problems_between_files = problems["interFileDependencies"].as_bool();
    const Value& folders = given["workspace"]["workspaceFolders"];
    // The second is "true" or the name to unregister it with.
    out.more_folders = folders["supported"].as_bool() && (folders["changeNotifications"].as_bool() || folders["changeNotifications"].is_string());
    return out;
}

} // namespace guoi::lsp
