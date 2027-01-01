module openas.aflow;

import std;
import openas;

namespace openas::aflow {

namespace {

// A bound as the grant of nobody in particular, which has the same words.
Grant as_grant(const Bound& b) { return {.actor = {Kind::agent, {}, {}}, .effect = b.effect, .scope = b.scope, .places = b.places}; }
constexpr std::string_view kNobody = "agent=";

}  // namespace

bool Bound::holds(const Verb& verb, std::optional<std::string_view> place) const {
    const auto g = as_grant(*this);
    return verb.effect <= effect && g.covers(verb.name) && (!verb.named || g.names(verb.name)) && g.reaches(place);
}

std::string format(const Bound& bound) { return openas::format(as_grant(bound)).substr(kNobody.size()); }

std::optional<Bound> parse_bound(std::string_view text) {
    if (text.contains('|')) return std::nullopt;  // a term is a grant's
    auto g = parse_grant(std::string(kNobody) + std::string(text));
    if (!g) return std::nullopt;
    return Bound{g->effect, std::move(g->scope), std::move(g->places)};
}

Limits Limits::within(const Limits& most) const noexcept {
    return {std::min(seconds, most.seconds), std::min(requests, most.requests), std::min(bytes, most.bytes)};
}

bool is_name(std::string_view text) noexcept {
    return text.size() == 64 && std::ranges::all_of(text, [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

bool asks_before(const Flow& flow, bool wanted, const std::function<bool(const Bound&)>& would_ask) {
    return !flow.may.empty() && (wanted || std::ranges::any_of(flow.may, [&](const Bound& b) { return asks_first(b.effect) && would_ask(b); }));
}

Decision decide(const Flow& flow, const Verb& verb, std::optional<std::string_view> place, std::uint32_t made, bool answered, Decision alone) {
    if (alone == Decision::refuse || verb.person || made >= flow.limits.requests) return Decision::refuse;
    const bool within = std::ranges::any_of(flow.may, [&](const Bound& b) { return b.holds(verb, place); });
    if ((verb.effect != Effect::read || verb.named) && !within) return Decision::refuse;
    return alone == Decision::ask && answered && within ? Decision::run : alone;
}

std::string in_code(std::string_view word) {
    std::string out;
    bool        up = false;
    for (const char c : word) {
        if (c == '-') up = !out.empty();
        else out += std::exchange(up, false) && c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
    }
    return out;
}

std::string declaration(std::span<const Verb> verbs, std::string_view types) {
    // Words neither a declaration nor a parameter can have as its name.
    static constexpr std::string_view kept[] = {"delete", "export", "import", "new", "in", "do", "with", "default", "function", "return", "switch", "this", "try", "typeof", "void", "while", "yield", "case", "class", "const", "enum", "extends", "for", "if", "else"};
    struct Node {
        const Verb*                             verb = nullptr;
        std::map<std::string, Node, std::less<>> below;
    };
    Node root;
    for (const auto& v : verbs) {
        if (v.person) continue;
        Node* at = &root;
        for (const auto part : std::string_view(v.name) | std::views::split('.')) at = &at->below[in_code(std::string_view(part))];
        at->verb = &v;
    }
    const auto one_line = [](std::string_view text) {
        std::string out(text);
        for (std::size_t at = 0; (at = out.find("*/", at)) != out.npos;) out.replace(at, 2, "* /");
        std::ranges::replace(out, '\n', ' ');
        return out;
    };
    const auto parameter = [](std::string_view word) {
        auto name = in_code(word);
        return std::ranges::contains(kept, name) ? name + "_" : name;
    };
    const auto signature = [&](const Verb& v) {
        std::string out = "(";
        for (const auto& a : v.arguments) {
            if (a.repeated) out += std::format("{}: (string | number)[], ", parameter(a.name));
            else out += std::format("{}{}: string | number, ", parameter(a.name), a.required ? "" : "?");
        }
        if (!v.options.empty()) {
            out += "options?: { ";
            for (const auto& o : v.options) out += std::format("{}?: {}; ", in_code(o.name), o.flag ? "boolean" : o.repeated ? "(string | number)[]" : "string | number");
            out += "}, ";
        }
        if (out.ends_with(", ")) out.resize(out.size() - 2);
        return out + std::format("): Promise<{}>", v.result.empty() ? "unknown" : v.result);
    };
    std::string out = "// What an action flow finds (openas 0.5, section 10). Written from the description of the verbs.\n";
    out += "declare const args: any\n/** Into the report. */\ndeclare function print(...what: unknown[]): void\n/** For so many seconds. */\ndeclare function wait(seconds: number): Promise<void>\n";
    out += "interface Failure extends Error { code: string; hint?: string; next?: { why: string; request: string[] }[] }\n";
    if (!types.empty()) out += std::string(types) + (types.ends_with('\n') ? "" : "\n");
    const auto write = [&](this const auto& self, const Node& node, std::string_view name, int depth) -> void {
        const std::string pad(static_cast<std::size_t>(depth) * 2, ' ');
        if (node.verb) out += std::format("{}/** {}. {} */\n", pad, one_line(node.verb->summary), openas::name(node.verb->effect));
        // Within an object any word is a name.
        if (depth == 0 && node.below.empty()) {
            if (!std::ranges::contains(kept, name)) out += std::format("declare function {}{}\n", name, signature(*node.verb));
            return;
        }
        if (node.below.empty()) {
            out += std::format("{}{}{}\n", pad, name, signature(*node.verb));
            return;
        }
        out += depth == 0 ? std::format("declare const {}: {{\n", name) : std::format("{}{}: {{\n", pad, name);
        if (node.verb) out += std::format("{}  {}\n", pad, signature(*node.verb));
        for (const auto& [below, one] : node.below) self(one, below, depth + 1);
        out += pad + "}\n";
    };
    for (const auto& [name, node] : root.below) write(node, name, 0);
    return out;
}

std::vector<std::string> check(const Decides& decides) {
    std::vector<std::string> out;
    const auto hold = [&](bool held, std::string_view what) { if (!held) out.emplace_back(what); };
    const Verb look{.name = "notes.list", .summary = "List", .effect = Effect::read}, edit{.name = "notes.edit", .summary = "Edit", .effect = Effect::reversible},
        remove{.name = "notes.delete", .summary = "Delete", .effect = Effect::irreversible}, send{.name = "mail.send", .summary = "Send", .effect = Effect::external},
        answer{.name = "ask.answer", .summary = "Answer", .effect = Effect::read, .person = true};
    const Flow reads{.name = std::string(64, 'a')}, notes{.name = std::string(64, 'b'), .may = {{Effect::irreversible, {"notes.*"}, {"work"}}}, .limits = {.requests = 3}};
    using enum Decision;
    hold(decides(reads, look, std::nullopt, 0, false, run) == run, "10.2 a flow without bounds reads");
    hold(decides(reads, edit, "work", 0, true, run) == refuse, "10.2 a flow without bounds only reads");
    hold(decides(notes, edit, "work/a", 0, false, run) == run, "10.2 what is within a bound is decided as alone");
    hold(decides(notes, edit, "home", 0, true, run) == refuse, "10.2 what is at no place of a bound is refused");
    hold(decides(notes, edit, std::nullopt, 0, true, run) == refuse, "10.2 what is at a place nobody can tell is refused");
    hold(decides(notes, send, "work", 0, true, run) == refuse, "10.2 what is above every bound is refused");
    hold(decides(notes, remove, "work", 0, true, refuse) == refuse, "10.2 a flow adds no rights");
    hold(decides(notes, answer, std::nullopt, 0, true, run) == refuse, "10.3 what is the person's own is refused");
    hold(decides(notes, remove, "work", 0, false, ask) == ask, "10.5 what asks is not let without the answer");
    hold(decides(notes, remove, "work", 2, true, ask) == run, "10.5 what was answered is let");
    hold(decides(reads, look, std::nullopt, 0, true, ask) == ask, "10.5 what asks for another reason asks");
    hold(decides(notes, look, std::nullopt, 3, true, run) == refuse, "10.6 no request is made beyond their number");
    return out;
}

}  // namespace openas::aflow
