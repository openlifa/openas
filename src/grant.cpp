module openas;

import std;

namespace openas {

namespace {

constexpr std::array<std::string_view, 3> decisions{"run", "ask", "refuse"};

// `a` or one of its chain has this name (§5.2).
bool has_name(const Actor& a, const Actor& named) {
    const auto wanted = short_form(named);
    return short_form(a) == wanted || std::ranges::contains(a.via, wanted);
}

// The actor that started `a`: the last of its chain, with the chain before it. None: the chain does not read.
std::optional<Actor> starter(const Actor& a) {
    auto from = parse(a.via.back());
    if (from) from->via.assign(a.via.begin(), a.via.end() - 1);
    return from;
}

// A link of a chain that is the system's owner (§5.4): it heads the chain.
bool owns(const Actor& a, const std::optional<Actor>& owner) {
    if (!a.via.empty()) return false;
    if (!owner) return a.kind == Kind::person;
    if (owner->name.empty()) return a.kind == Kind::person && owner->kind == Kind::person;
    return a.kind == owner->kind && a.name == owner->name;
}

// The first grant that `fits` the request and by which `actor` is let it (§5.10): one that names it with its chain, or
// one it holds while the actor that started it is let too. `used` gets that grant and those that let the ones before.
template <class Fits>
std::optional<std::size_t> let_by(const Actor& actor, std::span<const Grant> grants, const Fits& fits,
                                  const std::optional<Actor>& owner, std::vector<std::size_t>& used) {
    std::optional<bool> above;  // whether the one that started it is let, asked once
    std::vector<std::size_t> theirs;
    for (std::size_t index = 0; index < grants.size(); ++index) {
        const Grant& g = grants[index];
        if (!fits(g, index) || !g.holds_for(actor)) continue;
        const bool exact = !actor.via.empty() && g.actor == actor;
        if (!exact) {
            if (!above) {
                above = actor.via.empty();
                if (!actor.via.empty())
                    if (const auto from = starter(actor)) above = owns(*from, owner) || let_by(*from, grants, fits, owner, theirs).has_value();
            }
            if (!*above) continue;
        }
        used.push_back(index);
        if (!exact)
            for (const std::size_t other : theirs)
                if (!std::ranges::contains(used, other)) used.push_back(other);
        return index;
    }
    return std::nullopt;
}

// The grants a run of `verb` for `actor` goes by; empty: none.
std::vector<std::size_t> run_by(const Verb& verb, const Actor& actor, bool present, const Cap& cap, std::span<const Grant> grants,
                                const Context& context) {
    std::vector<std::size_t> used;
    if (verb.stops || (present && actor.kind == Kind::person) || !cap.allows(verb.effect) || verb.person) return used;
    const auto fits = [&](const Grant& g, std::size_t index) {
        const auto ran = index < context.ran.size() ? std::optional(context.ran[index]) : std::nullopt;
        return !g.answers && verb.effect <= g.effect && g.covers(verb.name) && g.reaches(context.place) && g.holds_at(context.now) && g.within(ran);
    };
    let_by(actor, grants, fits, context.owner, used);
    return used;
}

// The approvals an answer of `answering` to `asking` goes by; empty: none.
std::vector<std::size_t> answer_by(const Verb& verb, const Actor& asking, const Actor& answering, const Cap& cap,
                                   std::span<const Grant> grants, const Context& context) {
    std::vector<std::size_t> used;
    if (verb.stops || verb.person || !cap.allows(verb.effect)) return used;
    // Never its own: the asker is the approver, one of its delegates, or one it acts for.
    if (acts_for(asking, answering) || acts_for(answering, asking)) return used;
    const auto fits = [&](const Grant& g, std::size_t index) {
        const auto ran = index < context.ran.size() ? std::optional(context.ran[index]) : std::nullopt;
        return g.answers && g.answers_for(asking) && verb.effect <= g.effect && g.covers(verb.name) && g.reaches(context.place) &&
               g.holds_at(context.now) && g.within(ran);
    };
    let_by(answering, grants, fits, context.owner, used);
    return used;
}

}  // namespace

bool Grant::holds_for(const Actor& asking) const { return actor.via.empty() ? has_name(asking, actor) : acts_for(asking, actor); }

bool is_owner(const Actor& actor, bool present, const std::optional<Actor>& owner) {
    return owns(actor, owner) && (present || actor.kind != Kind::person);
}

bool Grant::covers(std::string_view verb) const {
    return std::ranges::any_of(scope, [&](const std::string& s) {
        if (s == "*") return true;
        if (s.ends_with(".*")) return verb.starts_with(std::string_view(s).substr(0, s.size() - 1));
        return s == verb;
    });
}

bool Grant::reaches(std::optional<std::string_view> place) const {
    if (places.empty()) return true;
    if (!place) return false;
    return std::ranges::any_of(places, [&](const std::string& held) {
        return *place == held || (place->size() > held.size() && place->starts_with(held) && (*place)[held.size()] == '/');
    });
}

bool Grant::holds_at(std::optional<std::chrono::sys_seconds> now) const { return !until || (now && *now < *until); }

bool Grant::within(std::optional<std::uint32_t> ran) const { return !runs || (ran && *ran < *runs); }

bool Grant::answers_for(const Actor& asking) const {
    if (!answers) return false;
    if (*answers == "*") return true;
    const auto named = parse(*answers);
    return named && has_name(asking, *named);
}

std::string format_time(std::chrono::sys_seconds time) { return std::format("{:%Y-%m-%dT%H:%M:%SZ}", time); }

std::optional<std::chrono::sys_seconds> parse_time(std::string_view text) {
    // YYYY-MM-DDThh:mm:ssZ, every digit there.
    if (text.size() != 20 || text[4] != '-' || text[7] != '-' || text[10] != 'T' || text[13] != ':' || text[16] != ':' || text[19] != 'Z') return std::nullopt;
    const auto number = [&](std::size_t at, std::size_t length) -> std::optional<int> {
        int value = 0;
        const auto [end, error] = std::from_chars(text.data() + at, text.data() + at + length, value);
        return error == std::errc{} && end == text.data() + at + length ? std::optional(value) : std::nullopt;
    };
    const auto year = number(0, 4), month = number(5, 2), day = number(8, 2), hour = number(11, 2), minute = number(14, 2), second = number(17, 2);
    if (!year || !month || !day || !hour || !minute || !second || *hour > 23 || *minute > 59 || *second > 59) return std::nullopt;
    const std::chrono::year_month_day date{std::chrono::year{*year}, std::chrono::month{static_cast<unsigned>(*month)}, std::chrono::day{static_cast<unsigned>(*day)}};
    if (!date.ok()) return std::nullopt;
    return std::chrono::sys_days{date} + std::chrono::hours{*hour} + std::chrono::minutes{*minute} + std::chrono::seconds{*second};
}

std::string format(const Grant& g) {
    std::string out = std::format("{}={}", format(g.actor), name(g.effect));
    if (!(g.scope.size() == 1 && g.scope[0] == "*"))
        for (std::size_t i = 0; i < g.scope.size(); ++i) {
            out += i ? "," : "@";
            out += g.scope[i];
        }
    for (std::size_t i = 0; i < g.places.size(); ++i) {
        out += i ? "," : "#";
        out += g.places[i];
    }
    if (g.until) out += "|until=" + format_time(*g.until);
    if (g.runs) out += std::format("|runs={}", *g.runs);
    if (g.answers) out += "|answers=" + *g.answers;
    return out;
}

namespace {

// A place: words of letters, digits and `-_.@`, between single slashes (§5.6).
bool place_text(std::string_view place) {
    if (place.empty() || place.front() == '/' || place.back() == '/' || place.contains("//")) return false;
    return std::ranges::all_of(place, [](char c) {
        return std::isalnum(static_cast<unsigned char>(c)) || c == '/' || c == '-' || c == '_' || c == '.' || c == '@';
    });
}

}  // namespace

std::optional<Grant> parse_grant(std::string_view text) {
    // Its terms come after the first '|', which nothing before them holds; a term this version does not know is
    // a grant not read (§5.5).
    std::optional<std::chrono::sys_seconds> until;
    std::optional<std::uint32_t> runs;
    std::optional<std::string> answers;
    if (const auto bar = text.find('|'); bar != std::string_view::npos) {
        for (auto terms = text.substr(bar + 1);;) {
            const auto next = terms.find('|');
            const auto term = terms.substr(0, next);
            const auto equals = term.find('=');
            if (equals == std::string_view::npos) return std::nullopt;
            const auto key = term.substr(0, equals), value = term.substr(equals + 1);
            if (key == "until" && !until) {
                until = parse_time(value);
                if (!until) return std::nullopt;
            } else if (key == "runs" && !runs) {
                // 1 or more, in decimal, no sign, no leading zero (§5.8).
                std::uint32_t count = 0;
                const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), count);
                if (value.empty() || value.front() == '0' || error != std::errc{} || end != value.data() + value.size()) return std::nullopt;
                runs = count;
            } else if (key == "answers" && !answers) {
                // `*`, or an actor in short form: a kind and a name, nothing it acts for (§5.9).
                const auto named = value == "*" ? std::nullopt : parse(value);
                if (value != "*" && (!named || !named->via.empty() || short_form(*named) != value)) return std::nullopt;
                answers = std::string(value);
            } else {
                return std::nullopt;
            }
            if (next == std::string_view::npos) break;
            terms.remove_prefix(next + 1);
        }
        text = text.substr(0, bar);
    }
    // Its places come after the last '#', which nothing before them holds.
    std::vector<std::string> places;
    if (const auto hash = text.rfind('#'); hash != std::string_view::npos) {
        for (auto list = text.substr(hash + 1);;) {
            const auto comma = list.find(',');
            const auto one = list.substr(0, comma);
            if (!place_text(one)) return std::nullopt;
            places.emplace_back(one);
            if (comma == std::string_view::npos) break;
            list.remove_prefix(comma + 1);
        }
        text = text.substr(0, hash);
    }
    // The grant's '=' is the last one: an actor's `;via=` comes before it, and
    // an effect and a scope have none. A name may hold '@', an effect cannot.
    const auto eq = text.rfind('=');
    if (eq == std::string_view::npos) return std::nullopt;
    const auto rest = text.substr(eq + 1);
    const auto at = rest.find('@');
    auto actor = parse(text.substr(0, eq));
    auto effect = parse_effect(rest.substr(0, at));
    if (!actor || !effect) return std::nullopt;
    Grant g{std::move(*actor), *effect, {}, std::move(places), until, runs, std::move(answers)};
    if (at == std::string_view::npos) {
        g.scope = {"*"};
        return g;
    }
    for (auto list = rest.substr(at + 1);;) {
        const auto comma = list.find(',');
        const auto one = list.substr(0, comma);
        if (one.empty()) return std::nullopt;
        g.scope.emplace_back(one);
        if (comma == std::string_view::npos) return g;
        list.remove_prefix(comma + 1);
    }
}

std::string_view name(Decision d) noexcept { return decisions[static_cast<std::size_t>(d)]; }

std::optional<std::size_t> granted_by(const Verb& verb, const Actor& actor, bool present, const Cap& cap, std::span<const Grant> grants, const Context& context) {
    const auto used = run_by(verb, actor, present, cap, grants, context);
    return used.empty() ? std::nullopt : std::optional(used.front());
}

std::vector<std::size_t> counted_against(const Verb& verb, const Actor& actor, bool present, const Cap& cap, std::span<const Grant> grants,
                                         const Context& context) {
    return run_by(verb, actor, present, cap, grants, context);
}

std::optional<std::size_t> approved_by(const Verb& verb, const Actor& asking, const Actor& answering, const Cap& cap, std::span<const Grant> grants,
                                       const Context& context) {
    const auto used = answer_by(verb, asking, answering, cap, grants, context);
    return used.empty() ? std::nullopt : std::optional(used.front());
}

std::vector<std::size_t> answer_counted_against(const Verb& verb, const Actor& asking, const Actor& answering, const Cap& cap,
                                                std::span<const Grant> grants, const Context& context) {
    return answer_by(verb, asking, answering, cap, grants, context);
}

Decision decide(const Verb& verb, const Actor& actor, bool present, const Cap& cap, std::span<const Grant> grants, const Context& context) {
    if (verb.stops) return Decision::run;
    if (present && actor.kind == Kind::person) return asks_first(verb.effect) ? Decision::ask : Decision::run;
    if (!cap.allows(verb.effect) || verb.person) return Decision::refuse;
    if (granted_by(verb, actor, present, cap, grants, context)) return Decision::run;
    return asks_first(verb.effect) ? Decision::ask : Decision::run;
}

Decision decide(const Verb& verb, const Actor& actor, bool present, const Cap& cap, std::span<const Grant> grants,
                std::optional<std::string_view> place) {
    return decide(verb, actor, present, cap, grants, Context{.place = place, .now = std::nullopt});
}

}  // namespace openas
