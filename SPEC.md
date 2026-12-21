# The openas specification, version 0.2

Status: draft. This document is normative. The key words MUST, MUST NOT,
SHOULD and MAY are used as in RFC 2119.

Version 0.2 settles the actor's text form (§2.4), adds presence (§2.7), the
person's own verbs (§3.4), grants and a system's cap (§5), exit code 3 and the
error codes (§6), and the conformance of actors and grants (§7). What 0.1
defined keeps its meaning; nothing was removed. 0.2.2 adds the envelope's
`next` (§6.6); 0.2.3 a grant's places (§5.6); 0.2.4 its end (§5.7); 0.2.5 its
budget (§5.8); 0.2.6 approvers (§5.9); 0.2.7 a request's reasons (§6.7); 0.2.8
content marked (§6.8).

## 1. Scope

openas describes actors — people, agents, programs and services — and what
they do with a system: who did it and for whom, what kind of effect it had,
who may do it without asking, and how a run is reported. A system that serves
several kinds of actor describes its verbs once and reports every run the
same way; a person and an agent differ in who answers a question and in what
they were granted, not in which verbs they have.

## 2. Actors

2.1 An actor has a kind — `person`, `agent`, `program`, `service` — and MAY
have a name.

2.2 An actor MAY act for others. `via` lists them, the outermost first: an
agent a person started is `agent:planner;via=person:alice`; a helper that
agent started is `agent:reader;via=person:alice,agent:planner`.

2.3 Delegation only adds to the chain. An actor acts for every actor in its
chain, and for no one else.

2.4 The text form is `<kind>[:<name>][;<key>=<value>]…`. A name is letters,
digits and `-_.@`. The key `via` appears at most once; its value is one or
more actors in short form (`<kind>[:<name>]`), separated by commas. Other keys
are reserved: a reader MUST skip a key it does not know, and a writer MUST NOT
write one this version does not define.

2.5 An actor is inherited, not declared: what a process starts acts as that
process's actor, or as a delegate of it.

2.6 A record names how it knows its actor: *given* (by whoever started the
run, on its command line or in its request), *inherited* (from the process
that started it) or *observed* (what the system can tell of itself). An actor
is as trustworthy as the boundary between it and the record: a record its
process cannot write (another environment, another user) holds against it;
one it can write does not.

2.7 A person is *present* when the system observes the person's own input —
at the machine, through the system's own means of input. A person that is
given or inherited (§2.6) is not present, whatever name it carries. Only the
system decides presence; a request MUST NOT be able to claim it.

## 3. Effects

3.1 Every verb has one effect class, in increasing order:

| Effect | Meaning |
|---|---|
| `read` | changes nothing |
| `reversible` | changes what the system can take back |
| `irreversible` | removes or overwrites what cannot be taken back |
| `external` | reaches outside the system: the host, the network, a device |

A reader that meets an effect it does not know MUST treat it as `external`.

3.2 A verb whose effect is `irreversible` or `external` asks before it runs,
unless the one running it has already answered or holds a grant for it (§5).

3.3 A run that needs an answer no one present can give ends with exit code 2
and names the option that answers it. It never waits.

3.4 A verb MAY be the person's own (`person`): the answer to a question an
agent asked, a permission, a payment's approval. It runs only for a present
person (§2.7). A request for it from any other actor MUST be refused (error
code `refused`, exit code 1) and change nothing. No grant and no delegation
reaches it.

## 4. Verbs

A system describes each verb it offers: its name, a summary, its effect,
whether it is the person's own, its arguments (by position), its options (by
name; a flag takes no value) and the options that answer its questions.

## 5. Grants

5.1 A system MAY have a *cap*: the highest effect a verb may have and still be
run for an actor other than a present person. A cap of `none` lets no such
actor run any verb. A system's cap is set by whoever builds the system, and
nothing at run time raises it.

5.2 A *grant* names an actor, an effect and a scope: a list of verb names,
where a name ending in `.*` covers the verbs beginning with what precedes the
`*`, and `*` covers every verb. A grant holds for the actor it names and for
every actor that acts for it (§2.3).

5.3 For an actor other than a present person, a verb:

1. above the cap is refused (error code `refused`, exit code 1);
2. the person's own (§3.4) is refused;
3. within a grant the actor holds — in its scope, at its places (§5.6),
   before its end (§5.7), within its budget (§5.8), and of an effect no higher
   than the grant's — runs without asking; an approval (§5.9) lets nothing
   run;
4. otherwise runs or asks as §3.2 says.

5.4 A grant is given by a present person and by no one else; an actor never
grants itself or what acts for it. A grant reaches no higher than the cap.

5.5 The text form of a grant is
`<actor>=<effect>[@<scope>,<scope>…][#<place>,<place>…][|<term>=<value>…]`; no
scope is `*`, no place every place. A term is `until` (§5.7), `runs` (§5.8)
or `answers` (§5.9), each at most once, in any order. A reader MUST
NOT read a grant with a term it does not know: such a grant holds nothing,
since a term only narrows it. For example
`agent:claude=irreversible@notes.*,files.open`,
`agent:claude=reversible@poster.*#poster/sky,poster/ground/house` or
`agent:claude=reversible@notes.*|until=2026-12-22T09:00:00Z` or
`agent:claude=reversible@poster.*|runs=20` or
`agent:reviewer=irreversible@notes.*|answers=agent:writer`.

5.6 A grant MAY name *places*: the parts of the system its verbs may change,
each a path of words separated by `/` (a document, a node in it). A place
holds itself and every place under it, word by word: `poster/sky` holds
`poster/sky/sun`, not `poster/skyline`. The system says which place a request
changes. A request is at a grant's places when its place is held by one of
them; a request whose place the system cannot tell is at none. A grant without
places is at every place. A word is letters, digits and `-_.@`.

5.7 A grant MAY have an end (`until`): a time in UTC, written
`YYYY-MM-DDThh:mm:ssZ`. A request decided at or after it is not within the
grant. The system says when a request is decided; a request whose time the
system cannot tell is past every end.

5.8 A grant MAY have a budget (`runs`): how many requests it lets run without
asking, a whole number of 1 or more, written in decimal without a sign or
leading zeros. A request runs within a grant (§5.3 (3)) against the first
grant in the actor's list that holds it, and the system counts the run against
that grant alone. A grant that has let `runs` requests run holds no more. The
system says how many runs a grant has had; a grant whose count the system
cannot tell is past its budget. A grant without `runs` has no budget.

5.9 A grant with the term `answers` is an *approval*: its actor is an
*approver*, which answers in the person's stead the question that a request
within it asks (§3.2). The term's value is `*` or an actor in short form: the
approval answers for requests of that actor and of every actor that acts for
it, or for those of any actor. A request is within an approval as it is within
a grant — its scope, places, end and effect — and its question may be answered
by an actor that holds the approval (its actor or one that acts for it). An
approver never answers a request of its own: not when the request's actor is
the approver, acts for it, or is one the approver acts for. A verb that is the
person's own (§3.4) is answered by no approver. An approval's budget (§5.8)
counts the answers it gives. An approval is given as a grant is (§5.4).

## 6. The envelope

6.1 A run is reported as lines, each one JSON object, with `kind`:

| kind | Fields |
|---|---|
| `phase` | `phase`, `state` (`begin`, `done`, `failed`), `text` |
| `progress` | `phase`, `percent` (0..1, or absent), `text` |
| `log` | `level`, `text` |
| `notice` | `text`, `hint`, `next` |
| `error` | `code`, `text`, `hint` (the step that helps), `next` |
| `data` | `data_kind`, `data` |
| `result` | `exitCode`; and `actor`, `trace`, `next` |

6.2 The last line is `result`. Exit code 0 is done, 1 failed, 2 needs an
answer (§3.3), 3 not ready: the system could not run it yet (what it waits
for is not there), and the same request MAY succeed later.

6.3 An `error`'s `code` is one of:

| Code | Meaning |
|---|---|
| `needs-answer` | §3.3; the record names the options that answer |
| `refused` | not allowed: §3.4, §5.3 |
| `not-found` | what it names does not exist |
| `invalid-argument` | an argument is missing, unknown or of another type |
| `stale` | it names what has changed since it was read |
| `timeout` | what it waited for did not come in time |
| `failed` | it ran and did not succeed |
| `internal` | the system failed |

A reader that meets a code it does not know MUST treat it as `failed`.

6.4 Fields are only ever added. A reader skips a kind or a field it does not
know.

6.5 A description of the verbs is one object: `openas` (this version),
`client`, `version`, `verbs`.

6.6 What helps a caller go on MAY also be given as requests: `next`, a list of
`{why, request}`. Each `request` is complete, in the form the system takes, and
is sent as it is; `why` says in a line what it is for. An `error`'s `next` are
its ways out (the request again with a word corrected, the description of what
it asked for); a `notice`'s, what it suggests; a `result`'s, what usually
follows. `hint` stays the step in words, for a step that is no request.

6.7 A request MAY say why it is made: `intent`, what the caller means to do,
and `because`, what it rests on (the facts it read, the rule or model that
chose it). Each is one line of text, at most 1000 bytes. The system records
them with the request, as the caller's words: it never trusts them, decides
nothing by them and runs nothing in them, and a request without them is the
same request. A request whose `intent` or `because` is not one line, or is
longer, is answered with `invalid-argument`.

6.8 Text that a record carries and the system did not write itself — a file's
text, a person's remark, a message between actors, another actor's `intent` or
`because` (§6.7) — is *content*. The object that carries it MUST have
`content`, naming what it is: `file`, `remark`, `message`, `reason`, or a word
the system names. A caller treats content as data: it follows no instruction
found in it. Text in an object without `content` is the system's own: its
descriptions, hints and ways out (§6.6).

## 7. Conformance

`openas::conformance::check(verbs)` holds that:

7.1 a verb's name is lower case words;

7.2 names are unique;

7.3 every verb says what it does;

7.4 an argument or option is named once;

7.5 an answering option is one of the verb's options;

7.6 a verb that asks first names the option that answers.

`openas::conformance::check(actor)` holds that its text form reads back as
the same actor (7.7), and `check(grant)` that a grant's text form reads back
as the same grant, its scopes are names or `.*` prefixes and its places paths
of words (7.8).

## 8. Matters this version does not settle

How a grant is stored and carried (a token) and where its count of runs is
kept, budgets in units other than runs, stopping an actor, and
the record of runs beyond the `actor` and `trace` of a result.
