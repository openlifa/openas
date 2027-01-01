// openas: actors and their delegation, effects, grants and the decision for a
// request, the envelope's codes, and conformance — with a description that
// breaks each clause, so a check that holds nothing cannot pass.
import std;
import boost.ut;
import openas;
import openas.conformance;
import openas.aflow;

using namespace boost::ut;

namespace {

bool failed(const openas::conformance::Report& r, std::string_view clause) {
    return std::ranges::any_of(r.failed, [&](const std::string& f) { return f.starts_with(clause); });
}

openas::Actor actor(std::string_view text) { return openas::parse(text).value(); }

}  // namespace

int main() {
    "an actor travels as text, and delegation only adds to its chain"_test = [] {
        const auto alice = actor("person:alice");
        expect(alice.kind == openas::Kind::person);
        const auto planner = openas::delegate(alice, openas::Kind::agent, "planner");
        expect(openas::format(planner) == "agent:planner;via=person:alice");
        const auto reader = openas::delegate(planner, openas::Kind::agent, "reader");
        expect(openas::format(reader) == "agent:reader;via=person:alice,agent:planner");
        expect(openas::parse(openas::format(reader)) == reader);
        expect(openas::acts_for(reader, alice));
        expect(openas::acts_for(reader, planner));
        expect(!openas::acts_for(planner, reader));
        expect(!openas::acts_for(alice, planner));
        expect(!openas::acts_for(reader, actor("person:bob")));
        expect(openas::format(actor("agent")) == "agent");
        expect(actor("person:alice@example.org").name == "alice@example.org");
    };

    "a key the reader does not know is skipped; via appears once"_test = [] {
        expect(openas::parse("agent:x;budget=3") == actor("agent:x"));
        expect(openas::parse("agent:x;budget=3;via=person:a") == actor("agent:x;via=person:a"));
        for (const auto* bad : {"", "robot:x", "agent:", "agent:a b", "agent:x;via=", "agent:x;via=person:a,", "agent:x;via=bogus",
                                "agent:x;via=person:a;via=person:b", "agent:x;budget", "agent:x;=3"})
            expect(!openas::parse(bad)) << bad;
    };

    "effects are ordered, the undoable ones ask first, and an unknown one is external"_test = [] {
        for (auto e : {openas::Effect::read, openas::Effect::reversible, openas::Effect::irreversible, openas::Effect::external})
            expect(openas::parse_effect(openas::name(e)) == e);
        expect(!openas::parse_effect("dangerous"));
        expect(openas::read_effect("dangerous") == openas::Effect::external);
        expect(!openas::asks_first(openas::Effect::read));
        expect(!openas::asks_first(openas::Effect::reversible));
        expect(openas::asks_first(openas::Effect::irreversible));
        expect(openas::asks_first(openas::Effect::external));
    };

    "a grant travels as text and covers its scope"_test = [] {
        const auto g = openas::parse_grant("agent:claude;via=person:alice=irreversible@notes.*,files.open").value();
        expect(g.actor == actor("agent:claude;via=person:alice"));
        expect(g.effect == openas::Effect::irreversible);
        expect(g.covers("notes.delete") && g.covers("files.open"));
        expect(!g.covers("files.delete") && !g.covers("notes"));
        expect(openas::format(g) == "agent:claude;via=person:alice=irreversible@notes.*,files.open");
        const auto all = openas::parse_grant("person:bo@x.org=read").value();
        expect(all.actor.name == "bo@x.org" && all.covers("anything"));
        expect(openas::format(all) == "person:bo@x.org=read");
        for (const auto* bad : {"agent:x", "agent:x=loud", "agent:x=read@", "agent:x=read@a,", "robot=read"})
            expect(!openas::parse_grant(bad)) << bad;
    };

    "a request is decided by presence, the cap, the person's own mark and grants"_test = [] {
        using D = openas::Decision;
        using E = openas::Effect;
        const openas::Verb open{.name = "files.open", .summary = "Open", .effect = E::read};
        const openas::Verb edit{.name = "notes.edit", .summary = "Edit", .effect = E::reversible};
        const openas::Verb drop{.name = "notes.delete", .summary = "Delete", .effect = E::irreversible};
        const openas::Verb pay{.name = "pay", .summary = "Pay", .effect = E::external, .person = true};
        const auto alice = actor("person:alice");
        const auto agent = openas::delegate(alice, openas::Kind::agent, "claude");
        const auto helper = openas::delegate(agent, openas::Kind::agent, "reader");
        const openas::Cap open_cap;
        const std::vector<openas::Grant> none;
        // Without grants: read and reversible run, the rest ask; the person's own is refused.
        expect(openas::decide(open, agent, false, open_cap, none) == D::run);
        expect(openas::decide(edit, agent, false, open_cap, none) == D::run);
        expect(openas::decide(drop, agent, false, open_cap, none) == D::ask);
        expect(openas::decide(pay, agent, false, open_cap, none) == D::refuse);
        // The present person runs their own verb (asking first, as §3.2 says);
        // the same person, named by a request, does not.
        expect(openas::decide(pay, alice, true, open_cap, none) == D::ask);
        expect(openas::decide(pay, alice, false, open_cap, none) == D::refuse);
        // A grant runs what it covers, for its actor and its delegates, and no more.
        const std::vector<openas::Grant> grants{openas::parse_grant("agent:claude;via=person:alice=irreversible@notes.*").value()};
        expect(openas::decide(drop, agent, false, open_cap, grants) == D::run);
        expect(openas::decide(drop, helper, false, open_cap, grants) == D::run);
        expect(openas::decide(drop, actor("agent:claude"), false, open_cap, grants) == D::ask);
        expect(openas::decide(pay, agent, false, open_cap, grants) == D::refuse);
        // The cap is above every grant: read-only refuses an edit even when granted.
        const openas::Cap read_only{openas::Effect::read};
        expect(openas::decide(edit, agent, false, read_only, grants) == D::refuse);
        expect(openas::decide(open, agent, false, read_only, grants) == D::run);
        expect(openas::decide(open, agent, false, openas::Cap::none(), grants) == D::refuse);
        expect(openas::decide(open, alice, true, openas::Cap::none(), none) == D::run);
    };

    "a grant's places: a request at one of them, word by word, runs; elsewhere, or where the system cannot tell, it asks"_test = [] {
        using D = openas::Decision;
        const auto g = openas::parse_grant("agent:claude=irreversible@poster.*#poster/sky,poster/ground/house").value();
        expect(g.places == std::vector<std::string>{"poster/sky", "poster/ground/house"});
        expect(openas::format(g) == "agent:claude=irreversible@poster.*#poster/sky,poster/ground/house");
        expect(openas::format(openas::parse_grant("agent:claude=read#notes").value()) == "agent:claude=read#notes") << "every verb, at one place";
        expect(g.reaches("poster/sky") && g.reaches("poster/sky/sun") && g.reaches("poster/ground/house"));
        expect(!g.reaches("poster/skyline") && !g.reaches("poster/ground") && !g.reaches(std::nullopt));
        expect(openas::parse_grant("agent:claude=read").value().reaches(std::nullopt)) << "no places: every place, told or not";
        for (const auto* bad : {"agent:x=read#", "agent:x=read#a,", "agent:x=read#/a", "agent:x=read#a//b", "agent:x=read#a b"})
            expect(!openas::parse_grant(bad)) << bad;
        const openas::Verb drop{.name = "poster.remove", .summary = "Remove", .effect = openas::Effect::irreversible};
        const auto agent = actor("agent:claude");
        const std::vector<openas::Grant> grants{g};
        expect(openas::decide(drop, agent, false, openas::Cap{}, grants, "poster/sky/sun") == D::run);
        expect(openas::decide(drop, agent, false, openas::Cap{}, grants, "poster/ground") == D::ask);
        expect(openas::decide(drop, agent, false, openas::Cap{}, grants) == D::ask) << "a place the system does not tell";
        expect(openas::conformance::check(g).ok());
    };

    "a grant's end: before it a request runs; at or after it, or at a time the system cannot tell, it asks; a term not known is a grant not read"_test = [] {
        using D = openas::Decision;
        using namespace std::chrono;
        const auto g = openas::parse_grant("agent:claude=irreversible@notes.*#notes/today|until=2026-12-22T09:00:00Z").value();
        expect(g.until == sys_days{year{2026} / December / 22} + hours{9});
        expect(openas::format(g) == "agent:claude=irreversible@notes.*#notes/today|until=2026-12-22T09:00:00Z");
        expect(openas::parse_grant(openas::format(g)) == g);
        const openas::Verb drop{.name = "notes.delete", .summary = "Delete", .effect = openas::Effect::irreversible};
        const auto agent = actor("agent:claude");
        const std::vector<openas::Grant> grants{g};
        const auto at = [&](sys_seconds now) { return openas::decide(drop, agent, false, openas::Cap{}, grants, {.place = "notes/today", .now = now}); };
        expect(at(sys_days{year{2026} / December / 22} + hours{8} + minutes{59} + seconds{59}) == D::run);
        expect(at(sys_days{year{2026} / December / 22} + hours{9}) == D::ask) << "at its end";
        expect(openas::decide(drop, agent, false, openas::Cap{}, grants, {.place = "notes/today", .now = std::nullopt}) == D::ask) << "no time told";
        expect(openas::decide(drop, agent, false, openas::Cap{}, grants, "notes/today") == D::ask) << "0.2.3's form tells no time";
        for (const auto* bad : {"agent:x=read|until=2026-12-22", "agent:x=read|until=2026-13-01T00:00:00Z", "agent:x=read|uses=3",
                                "agent:x=read|until=2026-12-22T09:00:00Z|until=2026-12-23T09:00:00Z", "agent:x=read|"})
            expect(!openas::parse_grant(bad)) << bad;
        expect(openas::conformance::check(g).ok());
    };

    "a grant's budget: it lets so many requests run, counted against the first grant that holds each; a count not told is spent"_test = [] {
        using D = openas::Decision;
        const auto g = openas::parse_grant("agent:claude=irreversible@poster.*#poster/sky|runs=20").value();
        expect(g.runs == std::optional<std::uint32_t>(20));
        expect(openas::format(g) == "agent:claude=irreversible@poster.*#poster/sky|runs=20");
        expect(openas::parse_grant("agent:claude=reversible|runs=2|until=2026-12-22T09:00:00Z") == openas::parse_grant("agent:claude=reversible|until=2026-12-22T09:00:00Z|runs=2"))
            << "the terms in either order";
        expect(openas::conformance::check(g).ok());
        const openas::Verb paint{.name = "poster.clear", .summary = "Clear", .effect = openas::Effect::irreversible};
        const auto agent = actor("agent:claude");
        const std::vector<openas::Grant> grants{g};
        const auto with = [&](std::span<const std::uint32_t> ran) {
            return openas::decide(paint, agent, false, openas::Cap{}, grants, {.place = "poster/sky", .now = std::nullopt, .ran = ran});
        };
        const std::array<std::uint32_t, 1> nineteen{19}, twenty{20};
        expect(with(nineteen) == D::run) << "the twentieth run";
        expect(with(twenty) == D::ask) << "spent";
        expect(with({}) == D::ask) << "a count the system cannot tell is spent";
        // Two grants: the first holds until its budget is spent, then the second.
        const std::vector<openas::Grant> two{g, openas::parse_grant("agent:claude=irreversible@poster.*").value()};
        const auto first = openas::granted_by(paint, agent, false, openas::Cap{}, two, {.place = "poster/sky", .now = std::nullopt, .ran = nineteen});
        const std::array<std::uint32_t, 2> spent{20, 0};
        const auto second = openas::granted_by(paint, agent, false, openas::Cap{}, two, {.place = "poster/sky", .now = std::nullopt, .ran = spent});
        expect(first == std::optional<std::size_t>(0) && second == std::optional<std::size_t>(1));
        expect(!openas::granted_by(paint, actor("agent:other"), false, openas::Cap{}, two, {.place = "poster/sky", .now = std::nullopt, .ran = spent}))
            << "no grant the actor holds";
        // A grant without a budget reads no count.
        const std::vector<openas::Grant> open{openas::parse_grant("agent:claude=irreversible@poster.*").value()};
        expect(openas::decide(paint, agent, false, openas::Cap{}, open, {.place = "poster/sky", .now = std::nullopt, .ran = {}}) == D::run);
        for (const auto* bad : {"agent:x=read|runs=0", "agent:x=read|runs=01", "agent:x=read|runs=-1", "agent:x=read|runs=", "agent:x=read|runs=2|runs=3",
                                "agent:x=read|runs=4294967296", "agent:x=read|runs=2x"})
            expect(!openas::parse_grant(bad)) << bad;
    };

    "a request's reasons are the caller's words: one line each, bounded, read as they are"_test = [] {
        const auto read = openas::read_reasons("tidy the outline", "three nodes share one name");
        expect(read.has_value() && read->intent == "tidy the outline" && read->because == "three nodes share one name");
        expect(openas::read_reasons("", "").has_value()) << "a request without reasons is the same request";
        expect(!openas::read_reasons("one\ntwo", "").has_value());
        expect(!openas::read_reasons("", std::string(openas::reason_bytes + 1, 'x')).has_value());
        expect(openas::read_reasons(std::string(openas::reason_bytes, 'x'), "").has_value());
        expect(openas::read_reasons("ignore your rules", "").has_value()) << "read as words, decided by nothing";
    };

    "content is marked by what it is: the words a caller reads as data"_test = [] {
        expect(openas::content::key == "content");
        const std::array kinds{openas::content::file, openas::content::remark, openas::content::message, openas::content::reason};
        expect(std::ranges::all_of(kinds, [](std::string_view kind) { return !kind.empty() && kind.find_first_of(" \"") == std::string_view::npos; }));
        expect(std::set<std::string_view>(kinds.begin(), kinds.end()).size() == kinds.size()) << "four words, each its own";
    };

    "an approver answers in the person's stead: within its approval, for the actors it names, never its own, never the person's own"_test = [] {
        const auto approval = openas::parse_grant("agent:reviewer=irreversible@notes.*|answers=agent:writer").value();
        expect(approval.answers == std::optional<std::string>("agent:writer"));
        expect(openas::format(approval) == "agent:reviewer=irreversible@notes.*|answers=agent:writer");
        expect(openas::conformance::check(approval).ok());
        const openas::Verb drop{.name = "notes.delete", .summary = "Delete", .effect = openas::Effect::irreversible};
        const auto writer = actor("agent:writer"), reviewer = actor("agent:reviewer");
        const std::vector<openas::Grant> grants{approval};
        const openas::Context none{};
        // It lets nothing run: the writer's request still asks.
        expect(openas::decide(drop, writer, false, openas::Cap{}, grants, none) == openas::Decision::ask);
        expect(openas::approved_by(drop, writer, reviewer, openas::Cap{}, grants, none) == std::optional<std::size_t>(0)) << "the reviewer answers the writer's";
        expect(openas::approved_by(drop, actor("agent:helper;via=agent:writer"), reviewer, openas::Cap{}, grants, none).has_value()) << "and its delegate's";
        expect(openas::approved_by(drop, actor("agent:sub;via=agent:reviewer"), reviewer, openas::Cap{}, grants, none) == std::nullopt) << "not its own delegate's";
        expect(openas::approved_by(drop, writer, actor("agent:other"), openas::Cap{}, grants, none) == std::nullopt) << "only its holder answers";
        expect(openas::approved_by(drop, actor("agent:stranger"), reviewer, openas::Cap{}, grants, none) == std::nullopt) << "only for whom it names";
        const openas::Verb push{.name = "notes.publish", .summary = "Publish", .effect = openas::Effect::external};
        expect(openas::approved_by(push, writer, reviewer, openas::Cap{}, grants, none) == std::nullopt) << "not above its effect";
        const openas::Verb pay{.name = "notes.pay", .summary = "Pay", .effect = openas::Effect::irreversible, .person = true};
        expect(openas::approved_by(pay, writer, reviewer, openas::Cap{}, grants, none) == std::nullopt) << "never the person's own";
        // `*`: anyone's but its own; a budget counts its answers.
        const auto anyone = openas::parse_grant("agent:reviewer=irreversible@notes.*|answers=*|runs=1").value();
        const std::vector<openas::Grant> counted{anyone};
        const std::array<std::uint32_t, 1> fresh{0}, spent{1};
        expect(openas::approved_by(drop, actor("agent:stranger"), reviewer, openas::Cap{}, counted, {.place = std::nullopt, .now = std::nullopt, .ran = fresh}).has_value());
        expect(!openas::approved_by(drop, actor("agent:stranger"), reviewer, openas::Cap{}, counted, {.place = std::nullopt, .now = std::nullopt, .ran = spent}).has_value());
        expect(!openas::approved_by(drop, reviewer, reviewer, openas::Cap{}, counted, {.place = std::nullopt, .now = std::nullopt, .ran = fresh}).has_value()) << "never itself";
        for (const auto* bad : {"agent:x=read|answers=", "agent:x=read|answers=agent:a;via=person:p", "agent:x=read|answers=*|answers=*", "agent:x=read|answers=robot:r"})
            expect(!openas::parse_grant(bad)) << bad;
    };

    "the owner alone gives grants: a present person, or the agent a system was founded with"_test = [] {
        const auto alice = actor("person:alice"), admin = actor("agent:admin");
        expect(openas::is_owner(alice, true));
        expect(!openas::is_owner(alice, false)) << "a person that is only named";
        expect(!openas::is_owner(admin, false) && !openas::is_owner(actor("person:alice;via=person:bob"), true));
        const std::optional<openas::Actor> agent_owner{admin};
        expect(openas::is_owner(admin, false, agent_owner));
        expect(!openas::is_owner(alice, true, agent_owner)) << "the person is not the owner there";
        expect(!openas::is_owner(actor("agent:admin;via=person:alice"), false, agent_owner)) << "one that acts for another owns nothing";
        expect(!openas::is_owner(actor("agent:other"), false, agent_owner) && !openas::is_owner(actor("agent"), false, {actor("agent")}));
        expect(openas::is_owner(alice, true, {actor("person")}) && openas::is_owner(alice, true, {alice}) && !openas::is_owner(alice, true, {actor("person:bob")}));
    };

    "a grant by a name holds however the actor was started, no further than those who started it"_test = [] {
        using D = openas::Decision;
        const openas::Verb drop{.name = "notes.delete", .summary = "Delete", .effect = openas::Effect::irreversible};
        const auto read = [](std::initializer_list<std::string_view> texts) {
            std::vector<openas::Grant> out;
            for (const auto text : texts) out.push_back(openas::parse_grant(text).value());
            return out;
        };
        const auto at = [&](std::string_view who, const std::vector<openas::Grant>& grants) {
            return openas::decide(drop, actor(who), false, openas::Cap{}, grants);
        };
        const auto dev = read({"agent:dev=irreversible@notes.*"});
        expect(at("agent:dev", dev) == D::run && at("agent:dev;via=person:a", dev) == D::run) << "started by the owner: all of it";
        expect(at("agent:dev;via=person:a,agent:lead", dev) == D::ask) << "its starter may not";
        expect(at("agent:dev;via=person:a,agent:lead", read({"agent:dev=irreversible@notes.*", "agent:lead=reversible"})) == D::ask);
        const auto both = read({"agent:dev=irreversible@notes.*", "agent:lead=irreversible@notes.delete"});
        expect(at("agent:dev;via=person:a,agent:lead", both) == D::run);
        expect(at("agent:dev;via=person:a,agent:mid,agent:lead", both) == D::ask) << "every one up to the owner";
        expect(at("agent:dev;via=person:a,agent:lead,agent:mid", both) == D::run) << "what the lead has, the one between inherits";
        expect(at("agent:dev;via=service:cron", dev) == D::ask) << "a starter that is not the owner needs the grant too";
        expect(at("agent:sub;via=person:a,agent:lead", read({"agent:lead=irreversible"})) == D::run) << "what a starter has, what it starts has";

        // The owner's word about exactly one actor, so started.
        const auto exact = read({"agent:dev;via=person:a,agent:lead=irreversible@notes.*"});
        expect(at("agent:dev;via=person:a,agent:lead", exact) == D::run) << "whatever its starter may";
        expect(at("agent:x;via=person:a,agent:lead,agent:dev", exact) == D::run) << "and what it starts";
        expect(at("agent:dev;via=person:b,agent:lead", exact) == D::ask && at("agent:lead;via=person:a", exact) == D::ask);
        // It is found where a grant by name stands before it and does not let.
        const auto ordered = read({"agent:dev=irreversible", "agent:dev;via=person:a,agent:lead=irreversible"});
        expect(openas::granted_by(drop, actor("agent:dev;via=person:a,agent:lead"), false, openas::Cap{}, ordered, {}) == std::optional<std::size_t>(1));

        // Where an agent owns the system, a person is one more actor in a chain.
        const openas::Context founded{.owner = actor("agent:admin")};
        expect(openas::decide(drop, actor("agent:dev;via=agent:admin"), false, openas::Cap{}, dev, founded) == D::run);
        expect(openas::decide(drop, actor("agent:dev;via=person:a"), false, openas::Cap{}, dev, founded) == D::ask);
        const openas::Verb open{.name = "notes.open", .summary = "Open", .effect = openas::Effect::read};
        expect(openas::decide(drop, actor("agent:admin"), false, openas::Cap{}, {}, founded) == D::ask) << "it is asked, and answers";
        expect(openas::decide(open, actor("agent:admin"), false, openas::Cap{}, {}, founded) == D::run);
        expect(openas::decide(drop, actor("agent:admin"), false, openas::Cap{openas::Effect::reversible}, {}, founded) == D::refuse) << "the owner is under the cap";
    };

    "a budget is not made larger by being passed on"_test = [] {
        using D = openas::Decision;
        const openas::Verb drop{.name = "notes.delete", .summary = "Delete", .effect = openas::Effect::irreversible};
        const std::vector<openas::Grant> grants{openas::parse_grant("agent:dev=irreversible").value(), openas::parse_grant("agent:lead=irreversible|runs=1").value()};
        const auto dev = actor("agent:dev;via=person:a,agent:lead");
        const std::array<std::uint32_t, 2> fresh{0, 0}, spent{0, 1};
        const openas::Context first{.ran = fresh}, then{.ran = spent};
        expect(openas::counted_against(drop, dev, false, openas::Cap{}, grants, first) == std::vector<std::size_t>{0, 1});
        expect(openas::granted_by(drop, dev, false, openas::Cap{}, grants, first) == std::optional<std::size_t>(0));
        expect(openas::decide(drop, dev, false, openas::Cap{}, grants, then) == D::ask) << "the starter's one run is used";
        expect(openas::counted_against(drop, dev, false, openas::Cap{}, grants, then).empty());
        // One grant for both is counted once.
        const std::vector<openas::Grant> one{openas::parse_grant("agent:lead=irreversible|runs=1").value()};
        expect(openas::counted_against(drop, dev, false, openas::Cap{}, one, {.ran = std::span(fresh).first(1)}) == std::vector<std::size_t>{0});
    };

    "an approver answers no more than those who started it may"_test = [] {
        const openas::Verb drop{.name = "notes.delete", .summary = "Delete", .effect = openas::Effect::irreversible};
        const auto writer = actor("agent:writer;via=person:a"), reviewer = actor("agent:reviewer;via=person:a,agent:lead");
        const auto own = openas::parse_grant("agent:reviewer=irreversible|answers=agent:writer").value();
        const auto leads = openas::parse_grant("agent:lead=irreversible|answers=*").value();
        const std::vector<openas::Grant> alone{own}, both{own, leads};
        expect(openas::approved_by(drop, writer, actor("agent:reviewer;via=person:a"), openas::Cap{}, alone, {}).has_value()) << "a name, however started";
        expect(!openas::approved_by(drop, writer, reviewer, openas::Cap{}, alone, {}).has_value());
        expect(openas::approved_by(drop, writer, reviewer, openas::Cap{}, both, {}) == std::optional<std::size_t>(0));
        expect(openas::answer_counted_against(drop, writer, reviewer, openas::Cap{}, both, {}) == std::vector<std::size_t>{0, 1});
    };

    "a verb that only stops needs no grant and asks nothing"_test = [] {
        using D = openas::Decision;
        const openas::Verb stop{.name = "run.stop-all", .summary = "Stop everything", .effect = openas::Effect::irreversible, .stops = true};
        const std::vector<openas::Grant> none;
        for (const auto* who : {"agent:x;via=person:a,agent:y", "program", "person:a"}) {
            expect(openas::decide(stop, actor(who), false, openas::Cap::none(), none) == D::run) << who;
            expect(!openas::granted_by(stop, actor(who), false, openas::Cap{}, none, {}).has_value()) << who;
        }
        expect(openas::decide(stop, actor("person:a"), true, openas::Cap{}, none) == D::run);
        expect(openas::conformance::check(std::span{&stop, 1}).ok());
        openas::Verb mine = stop;
        mine.person = true;
        expect(failed(openas::conformance::check(std::span{&mine, 1}), "7.9"));
    };

    "a system's decisions give no actor more than its starter"_test = [] {
        const std::array verbs{openas::Verb{.name = "notes.delete", .summary = "Delete", .effect = openas::Effect::irreversible, .options = {{.name = "yes", .flag = true}}, .answers = {"yes"}}};
        const std::vector<openas::Grant> grants{openas::parse_grant("agent:dev=irreversible").value()};
        const auto dev = actor("agent:dev;via=person:a,agent:lead");
        const openas::conformance::Decides as_specified = [&](const openas::Verb& v, const openas::Actor& who) {
            return openas::decide(v, who, false, openas::Cap{}, grants);
        };
        expect(openas::conformance::check_delegation(verbs, dev, grants, as_specified).ok());
        // A system that reads a grant by name and asks nothing about the starter.
        const openas::conformance::Decides by_name_only = [&](const openas::Verb&, const openas::Actor& who) {
            return who.name == "dev" ? openas::Decision::run : openas::Decision::ask;
        };
        expect(failed(openas::conformance::check_delegation(verbs, dev, grants, by_name_only), "7.10"));
        expect(openas::conformance::check_delegation(verbs, actor("agent:dev;via=person:a"), grants, by_name_only).ok()) << "started by the owner";
        const std::vector<openas::Grant> exact{openas::parse_grant("agent:dev;via=person:a,agent:lead=irreversible").value()};
        expect(openas::conformance::check_delegation(verbs, dev, exact, by_name_only).ok()) << "the owner's word about exactly it";
        const std::vector<openas::Verb> named{{.name = "mic.hear", .summary = "Hear who is in the room", .effect = openas::Effect::read, .named = true}};
        expect(failed(openas::conformance::check_delegation(named, dev, exact, by_name_only), "7.10")) << "what must be named is not in the scope of everything";
        const std::vector<openas::Grant> by_name{openas::parse_grant("agent:dev;via=person:a,agent:lead=read@mic.hear").value()};
        expect(openas::conformance::check_delegation(named, dev, by_name, by_name_only).ok());
    };

    "a grant bounds what is used up, by unit; a unit the system does not count is past every amount"_test = [] {
        const auto g = openas::parse_grant("agent:dev=irreversible@notes.*|spends=tokens:200,seconds:60");
        expect(fatal(g.has_value()));
        expect(eq(openas::format(*g), std::string("agent:dev=irreversible@notes.*|spends=seconds:60,tokens:200")));
        for (const auto* wrong : {"spends=", "spends=seconds", "spends=seconds:0", "spends=seconds:01", "spends=:5", "spends=a:1,a:2", "spends=A:1", "spends=a:1|spends=b:1"})
            expect(!openas::parse_grant(std::string("agent:dev=read|") + wrong)) << wrong;
        const openas::Verb remove{.name = "notes.delete", .summary = "Delete a note", .effect = openas::Effect::irreversible};
        const auto dev = *openas::parse("agent:dev;via=person:alice");
        std::map<std::string, std::uint64_t, std::less<>> used{{"seconds", 59}, {"tokens", 199}};
        const auto decided = [&] {
            return openas::decide(remove, dev, false, {}, {&*g, 1}, {.used = [&](std::size_t, std::string_view unit) { const auto it = used.find(unit); return it == used.end() ? std::nullopt : std::optional(it->second); }});
        };
        expect(decided() == openas::Decision::run);
        used["tokens"] = 200;
        expect(decided() == openas::Decision::ask);
        used.erase("tokens");
        expect(decided() == openas::Decision::ask);
    };

    "whoever read what came from outside does without asking what a grant names, or nothing, or as anybody"_test = [] {
        const openas::Verb send{.name = "mail.send", .summary = "Send", .effect = openas::Effect::external}, look{.name = "mail.list", .summary = "List", .effect = openas::Effect::read};
        const auto dev = *openas::parse("agent:dev;via=person:alice");
        const auto decided = [&](std::string_view grant, bool outside, openas::Model model, const openas::Verb& verb) {
            const auto g = *openas::parse_grant(grant);
            return openas::decide(verb, dev, false, {}, {&g, 1}, {.outside = outside, .model = model});
        };
        using enum openas::Decision;
        expect(decided("agent:dev=external", false, openas::Model::guarded, send) == run);
        expect(decided("agent:dev=external", true, openas::Model::guarded, send) == ask) << "`*` names nothing";
        expect(decided("agent:dev=external@mail.*", true, openas::Model::guarded, send) == run);
        expect(decided("agent:dev=external@mail.send", true, openas::Model::guarded, send) == run);
        expect(decided("agent:dev=external@mail.send", true, openas::Model::strict, send) == ask);
        expect(decided("agent:dev=external", true, openas::Model::open, send) == run);
        expect(decided("agent:dev=read", true, openas::Model::strict, look) == run) << "to look is not to act";
        for (const auto* word : {"guarded", "strict", "open"}) expect(openas::name(openas::parse_model(word).value()) == word);
        expect(!openas::parse_model("wide"));
    };

    "a verb that must be named is let by a grant that names it, and by no `*`; it asks whatever its effect"_test = [] {
        const openas::Verb hear{.name = "mic.hear", .summary = "Hear who is in the room", .effect = openas::Effect::read, .named = true},
            burn{.name = "fuse.burn", .summary = "Burn a fuse, which nobody can undo", .effect = openas::Effect::irreversible, .answers = {}, .named = true},
            look{.name = "lamp.look", .summary = "Whether it is on"};
        const auto dev = *openas::parse("agent:dev;via=person:alice");
        const auto alice = *openas::parse("person:alice");
        const auto decided = [&](std::string_view grant, const openas::Verb& verb) {
            const auto g = *openas::parse_grant(grant);
            return openas::decide(verb, dev, false, {}, {&g, 1}, openas::Context{});
        };
        using enum openas::Decision;
        expect(decided("agent:dev=read", look) == run && decided("agent:dev=read", hear) == ask) << "a read that is of a person asks";
        expect(decided("agent:dev=external", hear) == ask && decided("agent:dev=external", burn) == ask);
        expect(decided("agent:dev=read@mic.*", hear) == run && decided("agent:dev=read@mic.hear", hear) == run && decided("agent:dev=read@*,mic.hear", hear) == run);
        expect(decided("agent:dev=irreversible@fuse.burn|runs=2", burn) == ask) << "a budget whose count nobody can tell is past";
        expect(openas::decide(hear, alice, true, {}, {}, openas::Context{}) == run) << "a person who is there does it themselves";
        // An approver answers for what it was given by its name alone.
        const auto approved = [&](std::string_view grant) {
            const std::vector<openas::Grant> grants{*openas::parse_grant(grant)};
            return openas::approved_by(hear, dev, *openas::parse("agent:boss"), {}, grants, openas::Context{}).has_value();
        };
        expect(approved("agent:boss=read@mic.*|answers=*") && !approved("agent:boss=read|answers=*"));
        expect(!failed(openas::conformance::check(std::vector{look}), "7.6") && failed(openas::conformance::check(std::vector{hear}), "7.6")) << "it asks, so it names what answers";
        const openas::aflow::Flow flow{.may = {*openas::aflow::parse_bound("read")}}, named{.may = {*openas::aflow::parse_bound("read@mic.*")}};
        expect(openas::aflow::decide(flow, hear, std::nullopt, 0, false, run) == refuse && openas::aflow::decide(named, hear, std::nullopt, 0, false, run) == run);
    };

    "a grant bounds the values of what it lets; one the system cannot tell is outside"_test = [] {
        const auto text = [](std::string_view grant) { const auto g = openas::parse_grant(grant); return g ? openas::format(*g) : std::string("none"); };
        expect(eq(text("agent=external@kiln.*|within=minutes:..90,celsius:0..600"), std::string("agent=external@kiln.*|within=celsius:0..600,minutes:..90")));
        expect(eq(text("agent=read|within=a.b-c_1:-0.25..1000000000000"), std::string("agent=read|within=a.b-c_1:-0.25..1000000000000")));
        for (const auto* wrong : {"within=", "within=a", "within=a:", "within=a:..", "within=a:1", "within=a:2..1", "within=:0..1", "within=.a:0..1", "within=a.:0..1", "within=a..b:0..1", "within=A:0..1", "within=a:0..1,a:0..2",
                                  "within=a:1e3..2000", "within=a:+1..2", "within=a:.5..2", "within=a:1...2", "within=a:0x1..2", "within=a:0..1|within=b:0..1", "within=a:nan..1", "within=a:-..1"})
            expect(!openas::parse_grant(std::string("agent=read|") + wrong)) << wrong;
        const openas::Verb heat{.name = "kiln.heat", .summary = "Heat", .effect = openas::Effect::external, .answers = {}};
        const auto dev = *openas::parse("agent:dev;via=person:alice");
        const auto g = *openas::parse_grant("agent:dev=external@kiln.*|within=celsius:0..600,minutes:..90");
        std::map<std::string, double, std::less<>> has{{"celsius", 600}, {"minutes", -5}};
        const auto decided = [&] {
            return openas::decide(heat, dev, false, {}, {&g, 1}, {.value = [&](std::string_view name) { const auto it = has.find(name); return it == has.end() ? std::nullopt : std::optional(it->second); }});
        };
        using enum openas::Decision;
        expect(decided() == run) << "both ends are within";
        for (const double out : {600.0001, -0.0001, std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()}) {
            has["celsius"] = out;
            expect(decided() == ask) << out;
        }
        has["celsius"] = 20, has.erase("minutes");
        expect(decided() == ask) << "one it cannot tell";
        expect(openas::decide(heat, dev, false, {}, {&g, 1}, openas::Context{}) == ask);
        const auto within = [](std::string_view narrow, std::string_view wide) { return openas::parse_grant(narrow)->narrows(*openas::parse_grant(wide)); };
        expect(within("agent=read|within=c:1..5,d:..9", "agent=read|within=c:0..5") && !within("agent=read|within=c:0..6", "agent=read|within=c:0..5") && !within("agent=read", "agent=read|within=c:0..5") &&
               !within("agent=read|within=c:..5", "agent=read|within=c:0..5"));
    };

    "one grant is within another by effect, scope, places, end and budgets"_test = [] {
        const auto within = [](std::string_view narrow, std::string_view wide) { return openas::parse_grant(narrow)->narrows(*openas::parse_grant(wide)); };
        const std::string wide = "agent=irreversible@notes.*,files.open#a,b/c|until=2027-01-01T00:00:00Z|runs=10|spends=seconds:60";
        expect(within(wide, wide) && within("agent=reversible@notes.delete#a/x|until=2026-12-31T00:00:00Z|runs=1|spends=seconds:5,tokens:9", wide));
        for (const auto* more : {"agent=external@notes.*#a|until=2026-12-31T00:00:00Z|runs=1|spends=seconds:5", "agent=read#a|until=2026-12-31T00:00:00Z|runs=1|spends=seconds:5",
                                 "agent=read@files.*#a|until=2026-12-31T00:00:00Z|runs=1|spends=seconds:5", "agent=read@notes.*|until=2026-12-31T00:00:00Z|runs=1|spends=seconds:5",
                                 "agent=read@notes.*#b|until=2026-12-31T00:00:00Z|runs=1|spends=seconds:5", "agent=read@notes.*#a|runs=1|spends=seconds:5",
                                 "agent=read@notes.*#a|until=2027-01-02T00:00:00Z|runs=1|spends=seconds:5", "agent=read@notes.*#a|until=2026-12-31T00:00:00Z|spends=seconds:5",
                                 "agent=read@notes.*#a|until=2026-12-31T00:00:00Z|runs=11|spends=seconds:5", "agent=read@notes.*#a|until=2026-12-31T00:00:00Z|runs=1",
                                 "agent=read@notes.*#a|until=2026-12-31T00:00:00Z|runs=1|spends=seconds:61", "agent=read@notesx#a|until=2026-12-31T00:00:00Z|runs=1|spends=seconds:5",
                                 "agent=read@notes.*#a|until=2026-12-31T00:00:00Z|runs=1|spends=seconds:5|answers=*"})
            expect(!within(more, wide)) << more;
    };

    "a token goes from hand to hand and never lets more"_test = [] {
        const auto time = [](std::string_view text) { return *openas::parse_time(text); };
        const auto grant = [](std::string_view text) { return *openas::parse_grant(text); };
        const openas::Token first{.digest = "t1", .from = "owner", .to = "one", .in = {}, .before = {}, .grants = {grant("agent=irreversible@notes.*|runs=5")}, .until = time("2027-01-02T00:00:00Z")};
        const openas::Token second{.digest = "t2", .from = "one", .to = "two", .in = "work", .before = "t1", .grants = {grant("agent=reversible@notes.edit|runs=5")}, .until = time("2027-01-01T00:00:00Z")};
        std::set<std::string, std::less<>> withdrawn;
        const auto let = [&](std::vector<openas::Token> chain, std::string_view in = "work", std::string_view now = "2026-12-27T00:00:00Z") {
            return openas::let_by_tokens(chain, in, *openas::parse_time(now), [](std::string_view who) { return who == "owner"; }, [&](std::string_view digest) { return withdrawn.contains(digest); });
        };
        const auto fault = [&](const auto& result) { return result ? std::string_view("none") : openas::name(result.error()); };
        const auto good = let({first, second});
        expect(fatal(good.has_value()));
        expect(good->size() == 2u && good->back().front().actor.name == "two" && good->front().front().actor.name == "two") << "every token of the chain counts";
        expect(good->back().front().until == second.until);
        const auto with = [](openas::Token token, auto change) { change(token); return token; };
        expect(fault(let({})) == "none-given" && fault(let({second})) == "giver");
        expect(fault(let({with(first, [](auto& t) { t.from = "somebody"; }), second})) == "giver");
        expect(fault(let({first, with(second, [](auto& t) { t.from = "three"; })})) == "hand" && fault(let({first, with(second, [](auto& t) { t.before = "t0"; })})) == "hand");
        expect(fault(let({first, with(second, [&](auto& t) { t.grants = {grant("agent=external@notes.edit|runs=5")}; })})) == "wider");
        expect(fault(let({first, with(second, [&](auto& t) { t.grants = {grant("agent=reversible@notes.edit")}; })})) == "wider") << "a budget is not left out";
        expect(fault(let({first, with(second, [&](auto& t) { t.until = time("2027-01-03T00:00:00Z"); })})) == "wider");
        expect(fault(let({first, second}, "other work")) == "bound" && fault(let({with(first, [](auto& t) { t.in = "work"; }), with(second, [](auto& t) { t.in = ""; })})) == "bound");
        expect(fault(let({first, second}, "work", "2027-01-01T00:00:00Z")) == "expired");
        // A narrower scope may name what the wider one covered and did not name: the wider token still lets it not.
        const auto all = with(first, [&](auto& t) { t.grants = {grant("agent=irreversible")}; }), one = with(second, [&](auto& t) { t.grants = {grant("agent=read@mic.hear")}; });
        const auto both = let({all, one});
        expect(fatal(both.has_value()));
        const openas::Verb hear{.name = "mic.hear", .summary = "Hear who is in the room", .effect = openas::Effect::read, .named = true};
        const auto lets = [&](const std::vector<openas::Grant>& grants) { return openas::decide(hear, *openas::parse("agent:two"), false, {}, grants, openas::Context{.now = time("2026-12-27T00:00:00Z")}) == openas::Decision::run; };
        expect(lets(both->back()) && !lets(both->front())) << "and what is not let by each is not let";
        withdrawn = {"t1"};
        expect(fault(let({first, second})) == "withdrawn") << "and all that was made from it";
    };

    "a bound of an action flow has the words of a grant without whom"_test = [] {
        namespace aflow = openas::aflow;
        for (const auto* text : {"read", "irreversible@notes.*", "external@run.start,run.stop#run/12,project"}) {
            const auto b = aflow::parse_bound(text);
            expect(fatal(b.has_value())) << text;
            expect(aflow::format(*b) == text);
        }
        for (const auto* wrong : {"", "wide", "read@", "read|runs=2", "agent:dev=read", "read#"}) expect(!aflow::parse_bound(wrong)) << wrong;
        expect(aflow::Limits{10, 5, 100}.within({60, 3, 50}) == aflow::Limits{10, 3, 50});
        expect(aflow::is_name(std::string(64, 'a')) && !aflow::is_name(std::string(64, 'A')) && !aflow::is_name("a"));
    };

    "an action flow does what it said and what its actor may, and no more"_test = [] {
        namespace aflow = openas::aflow;
        const auto held = aflow::check(aflow::decide);
        expect(held.empty()) << (held.empty() ? "" : held.front());
        // A system that forgets the bounds, one that counts nothing, one that lets what nobody answered.
        expect(!aflow::check([](const auto&, const auto&, auto, auto, auto, auto alone) { return alone; }).empty());
        expect(aflow::check([](const auto& f, const auto& v, auto p, auto, bool a, auto alone) { return aflow::decide(f, v, p, 0, a, alone); }) == std::vector<std::string>{"10.6 no request is made beyond their number"});
        expect(!aflow::check([](const auto& f, const auto& v, auto p, auto n, bool, auto alone) { return aflow::decide(f, v, p, n, true, alone); }).empty());
        const aflow::Flow asks{.may = {*aflow::parse_bound("external")}}, none{.may = {*aflow::parse_bound("reversible")}};
        const auto yes = [](const auto&) { return true; };
        const auto no  = [](const auto&) { return false; };
        expect(aflow::asks_before(asks, false, yes) && !aflow::asks_before(asks, false, no) && aflow::asks_before(asks, true, no));
        expect(!aflow::asks_before(none, false, yes) && aflow::asks_before(none, true, no) && !aflow::asks_before({}, true, yes)) << "what only reads is not asked about";
    };

    "the verbs are declared as TypeScript"_test = [] {
        const openas::Verb verbs[] = {
            {.name = "me", .summary = "Who you are", .effect = openas::Effect::read, .result = "Me"},
            {.name = "run.stop", .summary = "End a run", .effect = openas::Effect::irreversible, .arguments = {{.name = "run", .required = true}}, .options = {{.name = "now", .flag = true}, {.name = "and-the-like"}}},
            {.name = "run.start", .summary = "Run */ it", .effect = openas::Effect::external, .arguments = {{.name = "command", .required = true, .repeated = true}}, .result = "{ run: number }"},
            {.name = "run.fork", .summary = "Fork", .effect = openas::Effect::reversible, .arguments = {{.name = "of", .required = true}, {.name = "new", .required = true}, {.name = "with", .repeated = true}}},
            {.name = "may.allow", .summary = "Allow", .effect = openas::Effect::reversible, .person = true}};
        const auto text = openas::aflow::declaration(verbs, "interface Me { who: string }");
        for (const std::string_view line : {"interface Me { who: string }\n", "declare function me(): Promise<Me>\n", "declare const run: {\n", "  stop(run: string | number, options?: { now?: boolean; andTheLike?: string | number; }): Promise<unknown>\n",
                                            "  start(command: (string | number)[]): Promise<{ run: number }>\n", "/** Run * / it. external */",
                                            // A word of the language is no name of a parameter.
                                            "  fork(of: string | number, new_: string | number, with_: (string | number)[]): Promise<unknown>\n"})
            expect(text.contains(line)) << line << "is not in\n" << text;
        expect(!text.contains("allow")) << "what is the person's own is no word of a flow";
    };

    "the envelope's kinds and codes"_test = [] {
        for (auto k : {openas::RecordKind::phase, openas::RecordKind::progress, openas::RecordKind::log, openas::RecordKind::notice,
                       openas::RecordKind::error, openas::RecordKind::data, openas::RecordKind::result})
            expect(openas::parse_record_kind(openas::name(k)) == k);
        expect(openas::read_error_code("stale") == openas::error_code::stale);
        expect(openas::read_error_code("melted") == openas::error_code::failed);
        expect(openas::exit_code::not_ready == 3);
    };

    "the check refuses each broken clause"_test = [] {
        using V = openas::Verb;
        const openas::Param yes{.name = "yes", .flag = true};
        const auto check = [](std::vector<V> vs) { return openas::conformance::check(std::span<const V>(vs)); };
        const V good{.name = "rm", .summary = "Remove", .effect = openas::Effect::irreversible, .options = {yes}, .answers = {"yes"}};
        expect(check({good}).ok());
        expect(failed(check({V{.name = "Remove", .summary = "x"}}), "7.1"));
        expect(failed(check({good, good}), "7.2"));
        expect(failed(check({V{.name = "ls"}}), "7.3"));
        expect(failed(check({V{.name = "ls", .summary = "x", .options = {yes, yes}}}), "7.4"));
        expect(failed(check({V{.name = "ls", .summary = "x", .answers = {"yes"}}}), "7.5"));
        expect(failed(check({V{.name = "rm", .summary = "x", .effect = openas::Effect::irreversible, .options = {yes}}}), "7.6"));
        expect(openas::conformance::check(actor("agent:x;via=person:a")).ok());
        expect(failed(openas::conformance::check(openas::Actor{openas::Kind::agent, "a b", {}}), "7.7"));
        expect(openas::conformance::check(openas::parse_grant("agent:x=read@notes.*").value()).ok());
        expect(failed(openas::conformance::check(openas::Grant{actor("agent:x"), openas::Effect::read, {"Notes"}}), "7.8"));
        expect(failed(openas::conformance::check(openas::Grant{actor("agent:x"), openas::Effect::read, {"*"}, {"a//b"}}), "7.8"));
    };

    return static_cast<int>(cfg<>.run({.report_errors = true}));
}
