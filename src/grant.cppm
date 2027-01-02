// openas:grant — who owns a system, who may run what without asking under its
// cap, and the decision for one request (SPEC.md §5).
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
// delegates without asking, as far as those who started them may too (§5.10).
struct Grant {
    Actor                    actor;
    Effect                   effect = Effect::read;
    std::vector<std::string> scope{"*"};  // verb names, `prefix.*`, or `*`
    std::vector<std::string> places;      // paths of words (§5.6); none: every place
    std::optional<std::chrono::sys_seconds> until;  // its end (§5.7); none: it has none
    std::optional<std::uint32_t> runs;               // its budget (§5.8): requests it lets run; none: no budget
    // An approval (§5.9): whose requests' questions its actor answers in the person's stead — "*" (anyone's) or an
    // actor's short form (that actor's and its delegates'). None: a grant that lets requests run.
    std::optional<std::string> answers;
    // What the runs it lets may use up, by unit (§5.12), sorted by unit; none: no bound.
    std::vector<std::pair<std::string, std::uint64_t>> spends{};
    // Between which a value of a request lies, both within (§5.16), sorted by name; none: no bound. An end that is
    // left out is infinite.
    struct Bound {
        std::string name;
        double      least = -std::numeric_limits<double>::infinity(), most = std::numeric_limits<double>::infinity();
        auto operator<=>(const Bound&) const = default;
    };
    std::vector<Bound> bounds{};

    // Whether it is a grant of `asking` (§5.2): an actor without a chain is a name, which `asking` or one of its
    // chain has, whoever started it; an actor with a chain is that one, which `asking` is or acts for.
    [[nodiscard]] bool holds_for(const Actor& asking) const;
    [[nodiscard]] bool covers(std::string_view verb) const;
    // Whether a request at `place` is at the grant's places (§5.6): held by one
    // of them, word by word. None: the system cannot tell, at none of them.
    [[nodiscard]] bool reaches(std::optional<std::string_view> place) const;
    // Whether a request decided at `now` is before the grant's end (§5.7). None:
    // the system cannot tell, past every end.
    [[nodiscard]] bool holds_at(std::optional<std::chrono::sys_seconds> now) const;
    // Whether a grant that has let `ran` requests run is within its budget (§5.8). None: the system cannot tell,
    // past every budget.
    [[nodiscard]] bool within(std::optional<std::uint32_t> ran) const;
    // Whether less than each amount is used up (§5.12): `used` says of a unit how much, none: the system cannot tell,
    // past every amount.
    [[nodiscard]] bool affords(const std::function<std::optional<std::uint64_t>(std::string_view unit)>& used) const;
    // Whether each value it bounds lies within (§5.16): `value` says what a request has under a name, none: the system
    // cannot tell, outside every bound.
    [[nodiscard]] bool bears(const std::function<std::optional<double>(std::string_view name)>& value) const;
    // Whether it names the verb: by its name or a prefix, and not by `*` alone (§3.5, §5.14).
    [[nodiscard]] bool names(std::string_view verb) const;
    // Whether it lets nothing that `other` does not, whoever either is for (§9.3): a token goes from hand to hand so.
    [[nodiscard]] bool narrows(const Grant& other) const;
    // Whether an approval answers for requests of `asking` (§5.9): its `answers` is `*`, or a name that `asking` or
    // one of its chain has. False for a grant that is no approval.
    [[nodiscard]] bool answers_for(const Actor& asking) const;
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

// How a system decides for whoever has read what came from outside (§5.14).
enum class Model : std::uint8_t {
    guarded,  // what cannot be taken back or leaves the system runs only where a grant names it
    strict,   // it asks, whatever is granted
    open,     // it is as with anybody
};
[[nodiscard]] std::string_view name(Model m) noexcept;
[[nodiscard]] std::optional<Model> parse_model(std::string_view word) noexcept;

// What the system tells of a request beyond its verb and actor: the place it
// changes (§5.6) and when it is decided (§5.7); none of either: it cannot tell.
struct Context {
    std::optional<std::string_view> place;
    std::optional<std::chrono::sys_seconds> now;
    // How many requests each grant has let run (§5.8), by its index in the grants decided over; a grant past the end
    // of the list: the system cannot tell. Only grants with a budget read it.
    std::span<const std::uint32_t> ran;
    // The system's owner (§5.4), as it was founded: an agent by its name, or a person. None: a person.
    std::optional<Actor> owner{};
    // How much of a unit the runs a grant let have used up (§5.12), by the grant's index; none: it cannot tell.
    std::function<std::optional<std::uint64_t>(std::size_t grant, std::string_view unit)> used{};
    // Whoever asks has read what came from outside, or was started by one that had (§5.14); and the system's model.
    bool  outside{false};
    Model model{Model::guarded};
    // What the request has under a name (§5.16); none: it cannot tell.
    std::function<std::optional<double>(std::string_view name)> value{};
};

// Whether `actor` is the system's owner, who alone gives grants (§5.4): nothing before it in a chain, and a person
// only where the system observes it present (§2.7). `owner` is as in `Context`.
[[nodiscard]] bool is_owner(const Actor& actor, bool present, const std::optional<Actor>& owner = std::nullopt);

// What a system does with a request for `verb` from `actor` (§5.3, §5.10, §5.11). `present`
// is the system's own observation that the actor is the person, at the
// machine (§2.7) — never what the request says.
[[nodiscard]] Decision decide(const Verb& verb, const Actor& actor, bool present, const Cap& cap,
                              std::span<const Grant> grants, const Context& context);
// The grant a request runs within (§5.3 (3)): its index in `grants`, the first that holds the request and that
// those who started the actor let (§5.10). None: no grant does (the request asks, runs or is refused by §5.3's
// other rules).
[[nodiscard]] std::optional<std::size_t> granted_by(const Verb& verb, const Actor& actor, bool present, const Cap& cap,
                                                    std::span<const Grant> grants, const Context& context);
// The grants the system counts that run against (§5.8, §5.10), each once: the one of `granted_by` first, then those
// by which the actors before it are let. Empty where `granted_by` is none.
[[nodiscard]] std::vector<std::size_t> counted_against(const Verb& verb, const Actor& actor, bool present, const Cap& cap,
                                                       std::span<const Grant> grants, const Context& context);
// The approval by which `answering` answers, in the person's stead, the question a request of `asking` for `verb`
// asks (§5.9): its index in `grants`, the first that holds it and that those who started the answering actor let
// (§5.10). None: no approval does — the request is not within one, the verb is the person's own or above the cap, or
// the answer would be the asker's own.
[[nodiscard]] std::optional<std::size_t> approved_by(const Verb& verb, const Actor& asking, const Actor& answering, const Cap& cap,
                                                     std::span<const Grant> grants, const Context& context);
// The approvals the system counts that answer against, as `counted_against` for a run.
[[nodiscard]] std::vector<std::size_t> answer_counted_against(const Verb& verb, const Actor& asking, const Actor& answering,
                                                              const Cap& cap, std::span<const Grant> grants,
                                                              const Context& context);
// The same, told the place alone (0.2.3).
[[nodiscard]] Decision decide(const Verb& verb, const Actor& actor, bool present, const Cap& cap,
                              std::span<const Grant> grants, std::optional<std::string_view> place = std::nullopt);

}  // namespace openas
