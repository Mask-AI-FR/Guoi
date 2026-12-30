// Pages and settings with places that a program fills in later.
#include "syntax/slots.hpp"
#include "syntax/open_file.hpp"

#include <doctest/doctest.h>

#include <string>
#include <string_view>

using namespace guoi;
using syntax::Kind;
using File = test::OpenFile;

namespace {

// "{{- |name| -}}" for each slot, and "[...]" for a comment.
std::string found(std::string_view text) {
    std::string out;
    for (const syntax::Slot& slot : syntax::slots(text)) {
        const auto part = [&](std::size_t from, std::size_t to) { return std::string(text.substr(from, to - from)); };
        if (!out.empty()) out += " ";
        if (slot.is_comment) out += "[" + part(slot.from, slot.to) + "]";
        else out += part(slot.from, slot.inside) + "|" + part(slot.inside, slot.close) + "|" + part(slot.close, slot.to);
    }
    return out;
}

} // namespace

TEST_CASE("the signs around a slot, in the languages that have them") {
    CHECK(found("a {{ name }} b") == "{{| name |}}");
    CHECK(found("{{- if .Values.a -}}{%- endif -%}") == "{{-| if .Values.a |-}} {%-| endif |-%}");
    CHECK(found("{{{ page }}} {{#each items}} {{/each}}") == "{{{| page |}}} {{#|each items|}} {{/|each|}}");
    CHECK(found("on: ${{ matrix.os }}") == "${{| matrix.os |}}");
    CHECK(found("<%= price %><%_ if (a) { _%>") == "<%=| price |%> <%_| if (a) { |_%>");
    CHECK(found("{# a #} {{! b }} {{!-- c }} --}} <%# d %> <%-- e --%>") == "[{# a #}] [{{! b }}] [{{!-- c }} --}}] [<%# d %>] [<%-- e --%>]");
    CHECK(found("{{/* like {{ this }} */ -}} {{ a }}") == "[{{/* like {{ this }} */ -}}] {{| a |}}");
    CHECK(found("{{}}") == "{{||}}");
}

TEST_CASE("signs without an end are no slot, and hide no other one") {
    CHECK(found("{{ a") == "");
    CHECK(found("{{ a\n{{ b }}") == "{{| b |}}");
    CHECK(found("{ { a } } < % b % > {% c }} <") == "");
    CHECK(found("{{ " + std::string(5000, 'x') + " }}") == "");
    CHECK(found("") == "");
}

TEST_CASE("settings with slots keep the colours of their own language") {
    File chart("yaml", R"({{- if .Values.enabled }}
kind: Deployment
metadata:
  name: {{ include "shop.name" . }}
  labels:
    {{- include "shop.labels" . | nindent 4 }}
spec:
  replicas: 3
  image: "{{ .Values.image }}:{{ .Values.tag | default "latest" }}"
{{- end }}
)");
    platform::settle();
    CHECK(chart.kind(0, "if") == Kind::keyword);
    CHECK(chart.kind(0, "{{-") == Kind::punctuation);
    CHECK(test::looks_plain(chart.kind(0, ".Values")));
    CHECK(test::looks_plain(chart.kind(1, "kind")));
    CHECK(chart.kind(1, "Deployment") == Kind::string);
    CHECK(test::looks_plain(chart.kind(3, "name")));
    CHECK(chart.kind(3, "include") == Kind::keyword);
    CHECK(chart.kind(3, "\"shop.name\"") == Kind::string);
    CHECK(chart.kind(7, "3") == Kind::number);
    CHECK(test::looks_plain(chart.kind(8, ".Values.image")));
    CHECK(chart.kind(8, ":{{") == Kind::string);
    CHECK(chart.kind(8, "\"latest\"") == Kind::string);
    CHECK(chart.folds() == "3-6 7-9");
}

TEST_CASE("a page with code between its tags is still a page") {
    File page("html", R"(<% if (items.length > 0) { %>
  <p title="<%= name("shop") %>" class="big">For {{ count|round(2) }} euros</p>
<% } %>
{% for item in items %}<b>{{ item.name }}</b>{% endfor %}
)");
    platform::settle();
    CHECK(page.kind(0, "if") == Kind::keyword);
    CHECK(page.kind(0, "0") == Kind::number);
    CHECK(page.kind(1, "p ") == Kind::tag);
    CHECK(page.kind(1, "title") == Kind::attribute);
    CHECK(page.kind(1, "name") == Kind::function);
    CHECK(page.kind(1, "class") == Kind::attribute);
    CHECK(page.kind(1, "\"big\"") == Kind::string);
    CHECK(page.kind(1, "For") == Kind::plain);
    CHECK(page.kind(1, "round") == Kind::function);
    CHECK(page.kind(3, "endfor") == Kind::keyword);
    CHECK(page.kind(3, "b>") == Kind::tag);
}

TEST_CASE("a slot in a text stands out, and an unknown file has colours only in its slots") {
    File texts("json", "{ \"hello\": \"Hello {{name}}!\" }\n");
    File flow("yaml", "jobs:\n  a:\n    if: ${{ github.event_name == 'push' }}\n    run: make ${{ matrix.jobs }}\n");
    File letter("template", "Dear {{ .Name }}, if you like\n{{ if .Open }}come 3 times{{ end }}\n");
    platform::settle();
    CHECK(texts.kind(0, "\"Hello") == Kind::string);
    CHECK(texts.kind(0, "{{name") == Kind::punctuation);
    CHECK(texts.kind(0, "name}}") == Kind::plain);
    CHECK(texts.kind(0, "!\"") == Kind::string);
    CHECK(flow.kind(2, "${{") == Kind::punctuation);
    CHECK(flow.kind(2, "'push'") == Kind::string);
    CHECK(flow.kind(3, "make") == Kind::string);
    CHECK(letter.kind(0, "if") == Kind::plain);
    CHECK(letter.kind(1, "if") == Kind::keyword);
    CHECK(letter.kind(1, "3") == Kind::plain);
}

TEST_CASE("a slot in a comment is a comment, and one behind it is not") {
    File play("yaml", "# made by {{ name }}\n# {{ a }} and {{ b }} too\nc: {{ d }} # {{ e }}\n{# f #}{{ g }}\n");
    File page("html", "<!-- old: {{ a }} --><b>{{ b }}</b><!-- c -->{{ d }}\n");
    platform::settle();
    CHECK(play.kind(0, "name") == Kind::comment);
    CHECK(play.kind(1, "{{ a") == Kind::comment);
    CHECK(play.kind(1, "b }}") == Kind::comment);
    CHECK(play.kind(2, "{{ d") == Kind::punctuation);
    CHECK(play.kind(2, "{{ e") == Kind::comment);
    CHECK(play.kind(3, "{# f") == Kind::comment);
    CHECK(play.kind(3, "{{ g") == Kind::punctuation);
    CHECK(page.kind(0, "{{ a") == Kind::comment);
    CHECK(page.kind(0, "{{ b") == Kind::punctuation);
    CHECK(page.kind(0, "{{ d") == Kind::punctuation);
}

TEST_CASE("while somebody types a slot, all colours are those of a file opened fresh") {
    for (const std::string_view language : {"yaml", "html", "json", "template"}) {
        File file(language, "a: \"b\"\nc: \nd: {{ e }}\n<p title=\"x\">y</p>\n");
        platform::settle();
        const std::string_view typed = "\"{{ if x }}\n{% y\n %}\"";
        for (std::size_t i = 0; i < typed.size(); ++i) {
            file.edit(10 + i, 0, typed.substr(i, 1));
            platform::settle();
            CAPTURE(language);
            CAPTURE(file.text.str());
            const test::Coloured live = test::visible(file.all(), file.text);
            const test::Coloured fresh = test::visible(syntax::colour(file.colours.language(), file.text), file.text);
            CHECK(test::first_difference(live, fresh) == "");
        }
    }
}
