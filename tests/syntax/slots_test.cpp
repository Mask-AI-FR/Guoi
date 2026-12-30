// Pages and settings with places that a program fills in later.
#include "syntax/slots.hpp"
#include "syntax/open_file.hpp"

#include <doctest/doctest.h>

#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace guoi;
using syntax::Kind;
using File = test::OpenFile;

namespace {

// "{{- |name| -}}" for each slot, and "[...]" for a comment.
std::string write(std::string_view text, const std::vector<syntax::Slot>& slots) {
    std::string out;
    for (const syntax::Slot& slot : slots) {
        const auto part = [&](std::size_t from, std::size_t to) { return std::string(text.substr(from, to - from)); };
        if (!out.empty()) out += " ";
        if (slot.holds == syntax::Holds::comment) out += "[" + part(slot.from, slot.to) + "]";
        else out += part(slot.from, slot.inside) + "|" + part(slot.inside, slot.close) + "|" + part(slot.close, slot.to);
    }
    return out;
}

std::string found(std::string_view text) { return write(text, syntax::slots(text)); }
std::string on_page(std::string_view text) { return write(text, syntax::slots_of_page(text)); }

} // namespace

TEST_CASE("the signs around a slot, in the languages that have them") {
    CHECK(found("a {{ name }} b") == "{{| name |}}");
    CHECK(found("{{- if .Values.a -}}{%- endif -%}") == "{{-| if .Values.a |-}} {%-| endif |-%}");
    CHECK(found("{{{ page }}} {{#each items}} {{/each}}") == "{{{| page |}}} {{#|each items|}} {{/|each|}}");
    CHECK(found("on: ${{ matrix.os }}") == "${{| matrix.os |}}");
    CHECK(found("<%= price %><%_ if (a) { _%>") == "<%=| price |%> <%_| if (a) { |_%>");
    CHECK(found("{# a #} {{! b }} {{!-- c }} --}} <%# d %> <%-- e --%>") == "[{# a #}] [{{! b }}] [{{!-- c }} --}}] [<%# d %>] [<%-- e --%>]");
    CHECK(found("{!! $page !!} {{-- {{ $a }} --}}") == "{!!| $page |!!} [{{-- {{ $a }} --}}]");
    CHECK(found("{{/* like {{ this }} */ -}} {{ a }}") == "[{{/* like {{ this }} */ -}}] {{| a |}}");
    CHECK(found("{{}}") == "{{||}}");
}

TEST_CASE("signs without an end are no slot, and hide no other one") {
    CHECK(found("{{ a") == "");
    CHECK(found("{{ a\n{{ b }}") == "{{| b |}}");
    CHECK(found("{ { a } } < % b % > {% c }} <") == "");
    CHECK(found("{{ " + std::string(5000, 'x') + " }}") == "");
    CHECK(found("'{{1,2},{3,4}}'") == ""); // a list of lists in SQL
    CHECK(found("") == "");
}

TEST_CASE("a word behind @ in a page says what the program does") {
    CHECK(on_page("<p>@if (count($a) > 3) yes @endif</p>") == "|@if (count($a) > 3)| |@endif|");
    CHECK(on_page("@foreach($a as $b){{ $b }}@endforeach") == "|@foreach($a as $b)| {{| $b |}} |@endforeach|");
    CHECK(on_page("} @else {") == "|@else|");
    CHECK(on_page("@include('a', [\n  'b' => 1,\n])\n@page \"/a\"") == "|@include('a', [\n  'b' => 1,\n])| |@page|");
    CHECK(on_page("@* no @if *@ @csrf") == "[@* no @if *@] |@csrf|");
    // Somebody is still typing.
    CHECK(on_page("@if (count($a)\n<p>)</p>") == "|@if|");
    CHECK(on_page("@if (count($a)\n  @endif)") == "|@if| |@endif|");
    CHECK(on_page("@if (") == "|@if|");
}

TEST_CASE("not every @ in a page is for a program") {
    CHECK(on_page("me@if.example me@empty @@if {@html a} @media (x) {} @page { } @page :first {} @") == "");
    CHECK(on_page("<a @error=\"x\" @show.once=\"y\" @class-name @if2 @iff @End>") == "");
    CHECK(on_page("the name @code{a} is @code { short }") == "|@code|");
    CHECK(on_page("@code{\n int a;\n}") == "@code{|\n int a;\n|}");
    CHECK(found("@if (a)") == "");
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

TEST_CASE("a page of Laravel or Angular has the colours of its words, and of its tags") {
    File file("html", R"(<ul class="list">
@foreach ($order->items as $item)
  <li @class(['big' => $item->price < 3])>{{ $item->name }}</li>
@endforeach
</ul>
@for (item of items; track item.id) {
  <li>if else</li>
} @empty {
  <!-- @if (a) -->
}
<style>
@media (min-width: 3px) { li { color: red } }
</style>
)");
    platform::settle();
    CHECK(file.kind(1, "@foreach") == Kind::keyword);
    CHECK(file.kind(1, "order") == Kind::plain);
    CHECK(file.kind(1, "as") == Kind::keyword);
    CHECK(file.kind(2, "li") == Kind::tag);
    CHECK(file.kind(2, "@class") == Kind::keyword);
    CHECK(file.kind(2, "'big'") == Kind::string);
    CHECK(file.kind(2, "3") == Kind::number);
    CHECK(file.kind(3, "@endforeach") == Kind::keyword);
    CHECK(file.kind(4, "ul") == Kind::tag);
    CHECK(file.kind(5, "@for") == Kind::keyword);
    CHECK(file.kind(6, "if") == Kind::plain);
    CHECK(file.kind(7, "@empty") == Kind::keyword);
    CHECK(file.kind(8, "@if") == Kind::comment);
    CHECK(file.kind(11, "@media") == Kind::keyword);
    CHECK(file.kind(11, "color") == file.kind(11, "min-width"));
    CHECK(file.folds() == "1-4 2-3 6-7 8-9 11-12");
}

TEST_CASE("the C# in a page has its colours and folds, and is no part of the page") {
    File file("html", R"(@page "/orders"
@if (orders is null)
{
    <p>Loading</p>
}
@code {
    // <b> is no tag
    private List<Order>? orders;

    protected override int Total(int limit)
    {
        return limit < 3 ? 1 : orders.Count;
    }
}
<p>@{ var open = 1; } @{{ open }} {@code a}</p>
)");
    platform::settle();
    CHECK(file.kind(0, "@page") == Kind::keyword);
    CHECK(file.kind(5, "@code") == Kind::keyword);
    CHECK(file.kind(6, "is no") == Kind::comment);
    CHECK(file.kind(7, "private") == Kind::keyword);
    CHECK(file.kind(9, "int") == Kind::type);
    CHECK(file.kind(9, "Total") == Kind::function);
    CHECK(file.kind(11, "return") == Kind::keyword);
    CHECK(file.kind(14, "p") == Kind::tag);
    CHECK(file.kind(14, "var") == Kind::keyword);
    CHECK(file.kind(14, "/p") == Kind::punctuation);
    CHECK(file.folds() == "2-4 6-13 10-12");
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
    constexpr std::string_view kSettings = "\"{{ if x }}\n{% y\n %}\"";
    constexpr std::string_view kPage = "@if (a < (b)\n) @{ c\n{} } @end";
    const auto cases = {std::pair("yaml", kSettings), std::pair("html", kSettings), std::pair("html", kPage), std::pair("json", kSettings),
                        std::pair("template", kSettings)};
    for (const auto& [language, typed] : cases) {
        File file(language, "a: \"b\"\nc: \nd: {{ e }}\n<p title=\"x\">y</p>\n@endif )\n");
        platform::settle();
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
