module openas;

import std;

namespace openas {

namespace {

constexpr std::array<std::string_view, 7> token_faults{"none-given", "giver", "hand", "wider", "bound", "expired", "withdrawn"};

// Whether every grant of `token` is within one of the token it was made from.
bool narrower(const Token& token, const Token& from) {
    return token.until <= from.until && std::ranges::all_of(token.grants, [&](const Grant& g) {
        return std::ranges::any_of(from.grants, [&](const Grant& wide) { return g.narrows(wide); });
    });
}

}  // namespace

std::string_view name(TokenFault f) noexcept { return token_faults[static_cast<std::size_t>(f)]; }

std::expected<std::vector<std::vector<Grant>>, TokenFault> let_by_tokens(std::span<const Token> chain, std::string_view in, std::chrono::sys_seconds now,
                                                            const std::function<bool(std::string_view)>& gives,
                                                            const std::function<bool(std::string_view)>& withdrawn) {
    if (chain.empty()) return std::unexpected(TokenFault::none_given);
    if (!gives(chain.front().from) || !chain.front().before.empty()) return std::unexpected(TokenFault::giver);
    for (std::size_t i = 0; i < chain.size(); ++i) {
        const Token& t = chain[i];
        if (now >= t.until) return std::unexpected(TokenFault::expired);
        if (withdrawn(t.digest)) return std::unexpected(TokenFault::withdrawn);
        // One that is bound to nothing may be bound by whoever passes it on; one that is bound stays so.
        if (!t.in.empty() && t.in != in) return std::unexpected(TokenFault::bound);
        if (i == 0) continue;
        const Token& from = chain[i - 1];
        if (t.from != from.to || t.before != from.digest) return std::unexpected(TokenFault::hand);
        if (!from.in.empty() && t.in != from.in) return std::unexpected(TokenFault::bound);
        if (!narrower(t, from)) return std::unexpected(TokenFault::wider);
    }
    std::vector<std::vector<Grant>> out;
    for (const Token& t : chain) {
        auto& theirs = out.emplace_back(t.grants);
        for (Grant& g : theirs) {
            g.actor = Actor{.kind = Kind::agent, .name = chain.back().to, .via = {}};
            if (!g.until || *g.until > t.until) g.until = t.until;
        }
    }
    return out;
}

}  // namespace openas
