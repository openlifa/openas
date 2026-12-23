// openas.conformance — what a system's description of its verbs, an actor,
// a grant and its decisions must hold (SPEC.md §7). Each failure names its clause.
export module openas.conformance;

import std;
import openas;

export namespace openas::conformance {

struct Report {
    int                      held = 0;
    std::vector<std::string> failed;  // "7.2 rm: names are unique"

    [[nodiscard]] bool ok() const noexcept { return failed.empty(); }
};

[[nodiscard]] Report check(std::span<const Verb> verbs);
[[nodiscard]] Report check(const Actor& actor);
[[nodiscard]] Report check(const Grant& grant);

// What a system does with a request of an actor for a verb, with all else as it is at one moment.
using Decides = std::function<Decision(const Verb&, const Actor&)>;
// Whether a system gives no actor of `actor`'s chain more than the one that started it (§5.10): of the verbs that
// ask first, none runs for one that does not run for its starter, unless the starter is the owner or a grant names
// the one with its chain. `owner` is as in `Context`.
[[nodiscard]] Report check_delegation(std::span<const Verb> verbs, const Actor& actor, std::span<const Grant> grants,
                                      const Decides& decides, const std::optional<Actor>& owner = std::nullopt);

}  // namespace openas::conformance
