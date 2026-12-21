// openas:grant — who may run what without asking, under a system's cap
// (SPEC.md §5), and the decision for one request.
export module openas:grant;

import std;
import :actor;
import :verb;

export namespace openas {

// The highest effect a verb may have and still run for an actor other than a
// present person; `none` lets no such actor run anything (§5.1).
struct Cap {
    std::optional<Effect> effect = Effect::external;  // nullopt: none

    [[nodiscard]] static Cap none() noexcept { return {std::nullopt}; }
    [[nodiscard]] bool allows(Effect e) const noexcept { return effect && e <= *effect; }
    bool operator==(const Cap&) const = default;
};

// `<actor>=<effect>[@<scope>,…][#<place>,…]` (§5.5): verbs in scope, of an
// effect no higher than `effect`, at its places, run for `actor` and its
// delegates without asking.
struct Grant {
    Actor                    actor;
    Effect                   effect = Effect::read;
    std::vector<std::string> scope{"*"};  // verb names, `prefix.*`, or `*`
    std::vector<std::string> places;      // paths of words (§5.6); none: every place
    std::optional<std::chrono::sys_seconds> until;  // its end (§5.7); none: it has none

    [[nodiscard]] bool covers(std::string_view verb) const;
    // Whether a request at `place` is at the grant's places (§5.6): held by one
    // of them, word by word. None: the system cannot tell, at none of them.
    [[nodiscard]] bool reaches(std::optional<std::string_view> place) const;
    // Whether a request decided at `now` is before the grant's end (§5.7). None:
    // the system cannot tell, past every end.
    [[nodiscard]] bool holds_at(std::optional<std::chrono::sys_seconds> now) const;
    bool operator==(const Grant&) const = default;
};

// A time as a grant's end is written (§5.7), and read back (none: not that form).
[[nodiscard]] std::string format_time(std::chrono::sys_seconds time);
[[nodiscard]] std::optional<std::chrono::sys_seconds> parse_time(std::string_view text);

[[nodiscard]] std::string format(const Grant& g);
[[nodiscard]] std::optional<Grant> parse_grant(std::string_view text);

enum class Decision : std::uint8_t {
    run,     // runs without asking
    ask,     // asks first: the run ends with exit code 2 unless answered (§3.3)
    refuse,  // refused: error code `refused`, exit code 1
};

[[nodiscard]] std::string_view name(Decision d) noexcept;

// What the system tells of a request beyond its verb and actor: the place it
// changes (§5.6) and when it is decided (§5.7); none of either: it cannot tell.
struct Context {
    std::optional<std::string_view> place;
    std::optional<std::chrono::sys_seconds> now;
};

// What a system does with a request for `verb` from `actor` (§5.3). `present`
// is the system's own observation that the actor is the person, at the
// machine (§2.7) — never what the request says.
[[nodiscard]] Decision decide(const Verb& verb, const Actor& actor, bool present, const Cap& cap,
                              std::span<const Grant> grants, const Context& context);
// The same, told the place alone (0.2.3).
[[nodiscard]] Decision decide(const Verb& verb, const Actor& actor, bool present, const Cap& cap,
                              std::span<const Grant> grants, std::optional<std::string_view> place = std::nullopt);

}  // namespace openas
