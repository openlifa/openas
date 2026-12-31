// openas.aflow — action flows (SPEC.md §10): one request whose content is code that makes requests. How far it goes at most, what is
// decided of each request in it, and its verbs as TypeScript declares them. No engine: that is the system's.
export module openas.aflow;

import std;
import openas;

export namespace openas::aflow {

// How far a flow goes at most (§10.1): the parts of a grant that say what, without whom.
struct Bound {
    Effect                   effect = Effect::read;
    std::vector<std::string> scope{"*"};
    std::vector<std::string> places;

    [[nodiscard]] bool holds(const Verb& verb, std::optional<std::string_view> place) const;
    bool operator==(const Bound&) const = default;
};
[[nodiscard]] std::string format(const Bound& bound);
[[nodiscard]] std::optional<Bound> parse_bound(std::string_view text);

struct Limits {
    std::uint64_t seconds = 60;
    std::uint32_t requests = 100;
    std::uint64_t bytes = 64 << 20;

    // The lesser of each.
    [[nodiscard]] Limits within(const Limits& most) const noexcept;
    bool operator==(const Limits&) const = default;
};

struct Flow {
    std::string        name;  // the SHA-256 of its text, 64 hexadecimal digits
    std::vector<Bound> may;
    Limits             limits{};
    bool operator==(const Flow&) const = default;
};
[[nodiscard]] bool is_name(std::string_view text) noexcept;

// Whether the system asks before it begins (§10.4): it is wanted, or `would_ask` says of a bound that a request within it asks whoever
// asked for the flow.
[[nodiscard]] bool asks_before(const Flow& flow, bool wanted, const std::function<bool(const Bound&)>& would_ask);

// What a system does with a request in a flow (§10.2 to §10.6). `alone`: what it would do with it outside of one (§5). `made`: how many
// requests the flow made before it. `answered`: the question of §10.4 was asked and answered with yes.
[[nodiscard]] Decision decide(const Flow& flow, const Verb& verb, std::optional<std::string_view> place, std::uint32_t made, bool answered, Decision alone);

// The verbs as a flow finds them (§10.11, §10.12), a file of TypeScript declarations. `types`: declarations of the names their `result`
// uses, written before them. A verb that is the person's own is left out.
[[nodiscard]] std::string declaration(std::span<const Verb> verbs, std::string_view types = {});
// A word as the code writes it: `and-the-like` is `andTheLike`.
[[nodiscard]] std::string in_code(std::string_view word);

// What a system decides of a request in a flow, as `decide` does.
using Decides = std::function<Decision(const Flow&, const Verb&, std::optional<std::string_view> place, std::uint32_t made, bool answered, Decision alone)>;
// What does not hold (§10.13), each with its clause.
[[nodiscard]] std::vector<std::string> check(const Decides& decides);

}  // namespace openas::aflow
