// openas:token — a grant that is carried from hand to hand (SPEC.md §9), as what a system decides by. How it is written
// and signed is openself's statement; whoever reads one gives it here once its signature is good.
export module openas:token;

import std;
import :grant;

export namespace openas {

// The kind of the statement (openself 3.3) and the members of its body.
namespace token_kind {
inline constexpr std::string_view token = "token", grants = "grants";
}

struct Token {
    std::string             digest;    // of the statement
    std::string             from, to;  // names of subjects (openself 2.3)
    std::string             in;        // the commitment it is bound to; empty: none
    std::string             before;    // the token it was made from; empty: it is the first
    std::vector<Grant>      grants;    // of nobody by itself: they are for whoever `to` is
    std::chrono::sys_seconds until;
};

enum class TokenFault : std::uint8_t {
    none_given,  // there is no token
    giver,       // the first was not given by a subject of this system
    hand,        // one was not given by whoever held the one before it, or is not made from that one
    wider,       // one lets more, or lasts longer, than the one before it
    bound,       // one is of another commitment than the one before it, or than the request
    expired,
    withdrawn,
};
[[nodiscard]] std::string_view name(TokenFault f) noexcept;

// What a chain lets its last holder (§9.3): the grants of each token, for the actor `agent:<to>` of the last. A request
// runs only within a grant of every one, and is counted against that one of each, so that no budget grows by being passed
// on. `gives`: whether a subject is one whose tokens this system takes; `withdrawn`: whether a token was taken back; `in`:
// the commitment of the request.
[[nodiscard]] std::expected<std::vector<std::vector<Grant>>, TokenFault> let_by_tokens(std::span<const Token> chain, std::string_view in,
                                                                                       std::chrono::sys_seconds now,
                                                                                       const std::function<bool(std::string_view)>& gives,
                                                                                       const std::function<bool(std::string_view)>& withdrawn);

}  // namespace openas
