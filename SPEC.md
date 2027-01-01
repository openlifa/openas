# The openas specification, version 0.6

Status: draft. This document is normative. The key words MUST, MUST NOT,
SHOULD and MAY are used as in RFC 2119.

Version 0.2 settles the actor's text form (§2.4), adds presence (§2.7), the
person's own verbs (§3.4), grants and a system's cap (§5), exit code 3 and the
error codes (§6), and the conformance of actors and grants (§7). What 0.1
defined keeps its meaning; nothing was removed. 0.2.2 adds the envelope's
`next` (§6.6); 0.2.3 a grant's places (§5.6); 0.2.4 its end (§5.7); 0.2.5 its
budget (§5.8); 0.2.6 approvers (§5.9); 0.2.7 a request's reasons (§6.7); 0.2.8
content marked (§6.8).

Version 0.3 changes one meaning of 0.2: a grant whose actor has no chain holds
for that name whoever started it (§5.2), no further than those who started it
(§5.10); in 0.2 it held for an actor without a chain and those acting for it.
Grants that name actors with their chains decide as before. It adds a system's
owner (§5.4), passing on (§5.10) and stopping (§5.11).

Version 0.4 adds the subjects of other systems as actors (§2.8), budgets in units
other than runs (§5.12), what a system gives a subject it knows (§5.13), requests
made after something from outside was read (§5.14) and tokens (§9). A grant of 0.3
decides as before. A reader of 0.3 does not read a grant with `spends` (§5.5).

Version 0.5 adds action flows (§10), which a system MAY offer, the shape of what a
verb gives (§4), and answers that hold for longer than the request (§5.15). What
0.4 decides it decides the same way.

Version 0.6 is for systems that have devices. It says which use of a device is
`external` (§3.1), and adds verbs that only a grant that names them lets (§3.5) and
bounds on a request's values (§5.16). Without them a request is decided as in 0.5;
a reader of 0.5 does not read a grant with `within` (§5.5).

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
chain, and for no one else. The last of its chain started it, and, the owner's
word apart (§5.10), it may never do more than that one may.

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

2.8 A subject of another system is an actor whose name is its name by
[openself](https://github.com/openlifa/openself), all 64 digits:
`agent:3f6c…`. A system MUST NOT let an actor have such a name that did not prove
it, and SHOULD show a person the word they gave it, not the one it gives itself.
What such an actor asks for has no chain of its own system: who stands behind it
there is content (§6.8).

## 3. Effects

3.1 Every verb has one effect class, in increasing order:

| Effect | Meaning |
|---|---|
| `read` | changes nothing |
| `reversible` | changes what the system can take back |
| `irreversible` | removes or overwrites what cannot be taken back |
| `external` | reaches outside the system: the host, the network, what a device does in the world |

A reader that meets an effect it does not know MUST treat it as `external`.

A device is set, and does something meanwhile. Where setting it back leaves nothing
behind, as of a lamp, that is `reversible`; what removes or overwrites what it keeps
is `irreversible`; and what it does to the world is `external`: heat, movement, what
a wire sends on to something nobody knows of.

3.2 A verb whose effect is `irreversible` or `external` asks before it runs,
unless the one running it has already answered or holds a grant for it (§5),
or the verb only stops (§5.11).

3.3 A run that needs an answer no one present can give ends with exit code 2
and names the option that answers it. It never waits.

3.4 A verb MAY be the person's own (`person`): the answer to a question an
agent asked, a permission, a payment's approval. It runs only for a present
person (§2.7). A request for it from any other actor MUST be refused (error
code `refused`, exit code 1) and change nothing. No grant and no delegation
reaches it.

3.5 A verb MAY have to be *named* (`named`). It is one of which `*` is not meant to
speak: it sees or hears a person, says where one is or what they typed; or nobody can
ever undo it, such as a fuse that is burnt. For an actor other than a present person
it asks before it runs, whatever its effect, and only a grant or an approval whose
scope names it or a prefix of it lets it; `*` does not. Its summary says which of the
two it is.

## 4. Verbs

A system describes each verb it offers: its name, a summary, its effect,
whether it is the person's own, whether a grant must name it (§3.5), whether it
only stops (§5.11), its arguments
(by position), its options (by name; a flag takes no value) and the options
that answer its questions. Of an argument or option that is a number with a unit it
says the unit. It MAY say what the verb gives: `result`, a type as
TypeScript writes one. A verb without it gives something nobody said the shape of.

## 5. Grants

5.1 A system MAY have a *cap*: the highest effect a verb may have and still be
run for an actor other than a present person. A cap of `none` lets no such
actor run any verb but one that only stops (§5.11). A system's cap is set by
whoever builds the system, and nothing at run time raises it, the system's
owner (§5.4) included.

5.2 A *grant* names an actor, an effect and a scope: a list of verb names,
where a name ending in `.*` covers the verbs beginning with what precedes the
`*`, and `*` covers every verb.

A grant whose actor has no chain is a grant to a name: it holds for an actor of
that kind and name, whoever started it. A grant whose actor has a chain holds
for that actor, so started, and no other of its name. Either holds as well for
every actor that acts for one it holds for (§2.3). What a grant holds for is let
to run only as §5.10 says.

5.3 For an actor other than a present person, a verb that does not only stop
(§5.11):

1. above the cap is refused (error code `refused`, exit code 1);
2. the person's own (§3.4) is refused;
3. within a grant the actor holds — in its scope, at its places (§5.6),
   before its end (§5.7), within its budget (§5.8), of values within its bounds
   (§5.16), and of an effect no higher than the grant's — and let to its whole
   chain (§5.10), runs without asking;
   an approval (§5.9) lets nothing run;
4. otherwise runs or asks as §3.2 and §3.5 say.

5.4 A grant is given by the system's *owner* and by no one else: no other actor
gives one, to itself, to what acts for it or to any other. The owner is a
present person (§2.7), unless the system was founded with an agent, by its name,
as its owner. Who owns a system is settled when it is founded, as its cap is; no
request and no grant changes it. An actor that acts for another is not the
owner.

Where the owner is an agent, giving a grant and answering a question are that
agent's and no person's own (§3.4): the system refuses them for every other
actor, and §5.9 reads the owner for the person. The owner needs no grant: what
it asks for runs, or asks as §3.2 and §3.5 say and it answers. A grant reaches no
higher than the cap, and neither does an owner that is not a present person.

5.5 The text form of a grant is
`<actor>=<effect>[@<scope>,<scope>…][#<place>,<place>…][|<term>=<value>…]`; no
scope is `*`, no place every place. A term is `until` (§5.7), `runs` (§5.8),
`answers` (§5.9), `spends` (§5.12) or `within` (§5.16), each at most once, in any
order. A reader MUST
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
leading zeros. A request runs within a grant (§5.3 (3)) against the first grant
in the actor's list that holds it and lets it, and the system counts the run
against that grant and those §5.10 names, and no other. A grant that has let
`runs` requests run holds no more. The system says how many runs a grant has
had; a grant whose count the system cannot tell is past its budget. A grant
without `runs` has no budget.

5.9 A grant with the term `answers` is an *approval*: its actor is an
*approver*, which answers in the owner's stead (§5.4) the question that a
request within it asks (§3.2). The term's value is `*` or an actor in short
form: the approval answers for requests of an actor of that name, whoever
started it, and of every actor that acts for one, or for those of any actor. A
request is within an approval as it is within a grant — its scope, places, end
and effect — and its question may be answered by an actor that holds the
approval (its actor or one that acts for it). An approver never answers a
request of its own: not when the request's actor is the approver, acts for it,
or is one the approver acts for. A verb that is the person's own (§3.4) is
answered by no approver. An approval's budget (§5.8) counts the answers it
gives. An approval is given as a grant is (§5.4).

5.10 Nobody starts an actor that may do more than it may itself. The *links* of
an actor are the actor and each actor of its chain with the chain before it: of
`agent:reader;via=person:alice,agent:planner` they are `person:alice`,
`agent:planner;via=person:alice` and the actor itself. §5.3 (3) lets a request
run only if, at the time it is decided, every link of its actor is let it: the
link is the system's owner (§5.4), or holds a grant the request is within. What
is taken from a starter is thereby taken at once from what it started.

The one exception is the owner's word about exactly one actor: a grant that
names a link with its chain lets that link whatever those before it hold.

For example, with `agent:reader=irreversible@notes.*`,
`agent:reader;via=person:alice` runs `notes.delete` without asking;
`agent:reader;via=person:alice,agent:planner` asks, unless `agent:planner` holds
a grant for it too, or the owner has granted
`agent:reader;via=person:alice,agent:planner`.

Whoever starts an actor MAY pass on less than it holds, and a system MAY pass on
less by a rule of its own; what was not passed on is not let. Passing on is not
giving (§5.4): it takes only from what the starter holds.

An approver is bound the same way: it answers only what every link of it is let
to answer.

A run is counted (§5.8) against the grant it runs within and against the grant
by which each link before it is let it, each grant once, and so is an answer: a
budget is not made larger by being passed on.

5.11 Stopping needs no grant. A system SHOULD let any actor stop what runs: a
verb that only stops runs without asking for every actor, whatever its grants,
its chain and the cap, and the system records who stopped what (§2.6). Such a
verb ends what is running and removes nothing that was made or kept; it is no
one's own (§3.4).

5.12 A grant MAY bound what the runs it lets use up (`spends`): a list of
`<unit>:<amount>`, each unit at most once, the amount written as `runs` is; for
example `spends=seconds:600,tokens:200000`. A unit is a word of small letters and
`-`; `seconds` is the time runs take, `tokens` what models read and wrote,
`bytes` what is sent and kept. A request runs within the grant while less than
each amount is used up. The system says how much is; a unit it does not count is
past every amount. What a run uses up is counted as its run is (§5.8, §5.10).

5.13 What a system lets a subject of another system (§2.8) do is a grant to its
name and nothing else: which verbs, up to which effect, at which places, how
often, for how much. That somebody is trusted more, or less, is another grant.
An actor without one is let what §3.2 lets anybody, at the places the system has
for strangers.

5.14 An actor has read what came from *outside* when content (§6.8) reached it
that a subject of another system wrote; so has every actor it starts. The system
marks it, and by its *model* decides what it asks for that asks first (§3.2):

| model | runs without asking |
|---|---|
| `guarded` | only within a grant whose scope names the verb or a prefix of it; `*` does not |
| `strict` | nothing |
| `open` | as for any actor |

`guarded` is the model where none is set. Where nobody is there to answer, what
asks is not done. Whoever founds the system sets the widest model there may be,
and an actor MAY have a narrower one. The mark is taken off by nobody but the
owner. An actor that has no grant at all MAY read what comes from outside for
another, which gets from it only values of a form that was fixed before it read:
that other is then not marked.

5.15 An answer holds for the request that asked, unless it says more: it MAY give a
grant for requests like it (§5.4). Where an approver answers (§5.9), it gives one
only as the owner let it, of a kind the owner named, and with an end (§5.7); a
system MAY end such a grant earlier, once nothing has run within it for a time
that the system says.

5.16 A grant MAY bound the values of the requests it lets (`within`): a list of
`<name>:<least>..<most>`, each name at most once; for example
`within=celsius:0..600,minutes:..90`. A name is words of small letters, digits, `-`
and `_`, joined by `.`: a value as the system's description of the verb names it. A
number is decimal, MAY begin with `-` and have a fraction, and is in the unit that
description states; either may be left out, and not both. A request is within the
grant when the system can tell each of these values for it and none lies outside,
both ends being within. Ends and values are compared as binary64, so a whole number
is exact to 2^53. Of a value the request does not have, or that is no number,
the system cannot tell. An approval (§5.9) is bounded likewise.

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

7.6 a verb that asks first, and does not only stop, names the option that
answers.

`openas::conformance::check(actor)` holds that its text form reads back as
the same actor (7.7), and `check(grant)` that a grant's text form reads back
as the same grant, its scopes are names or `.*` prefixes and its places paths
of words (7.8). `check(verbs)` holds as well that a verb that only stops is not
the person's own (7.9).

`check_delegation(verbs, actor, grants, decides)` holds that a system's
decisions give no link of an actor more than the one before it (7.10): of the
verbs that ask first, none runs without asking for a link and not for the link
before it, unless that one is the owner or a grant names the link with its
chain.

7.11 A token's chain is held to §9.3 by `openas::let_by_tokens`; a system that
decides by it gives no holder more than the one before.

## 8. Matters this version does not settle

How a grant is stored and where its counts are kept, how what runs is stopped,
how a system records what was passed on, and the record of runs beyond the
`actor` and `trace` of a result.

## 9. Tokens

9.1 A *token* is grants that are carried: a statement (openself §3) of kind
`token` from who gives it, `to` exactly one subject, with `until`. Its `body` has
`grants`, a list of text forms (§5.5) whose actor is `agent`, without a name: they
are for whoever the token is to. `in` names the commitment it is bound to, if
any.

9.2 Its holder MAY make another from it for somebody else: a token from the
holder whose `before` is the digest of the one it was made from, alone.

9.3 Whoever is asked takes a chain of tokens, the first first, only if

1. the first is from a subject of its own system that may give what it gives
   (§5.4), and has no `before`;
2. each other is from the subject the one before it is to, and names it in
   `before`;
3. each other lets no more than the one before it: every grant is within one of
   those, by effect, scope, places, end, budgets and bounds, and it ends no later;
4. each that is bound to a commitment is bound to that of the request, and what
   is made from a bound one is bound to the same;
5. none has ended, and none was withdrawn;
6. every signature is good, and the request is from the subject the last is to.

A request then runs within a grant of every token of the chain, for the actor
`agent:<name>` that the last is to, and is counted against that grant of each:
no budget grows by being passed on.

9.4 A token is checked by the system that is asked, which gave the first of the
chain. To withdraw one is therefore to write its digest down there: it holds at
once, for it and for all that was made from it.

9.5 A token holds no secret. Whoever finds one can do nothing with it: the
request has to be signed by the subject it is to.

## 10. Action flows

An *action flow* is one request whose content is code: it makes requests one by
one, and gives one result. It adds no rights. Before it begins it says how far it
goes at most, and afterwards what it did. A system MAY offer action flows; one that
does holds to this section.

10.1 A flow has

| Field | Meaning |
|---|---|
| `language` | `typescript`, the one this version defines (§10.11) |
| `text` | the code. The SHA-256 of its bytes, in hexadecimal, is the flow's *name* |
| `args` | a JSON value, which the code finds as `args` |
| `may` | its bounds: each `<effect>[@<scope>,…][#<place>,…]`, read as those parts of a grant are (§5.5) |
| `limits` | `seconds`, `requests` and `bytes` (of memory). The system has limits of its own, and the lesser one holds |

10.2 The actor of each request in a flow is the one that asked for the flow, and the
system decides it as §5 says of a request made alone. In addition a request that is
not a `read`, or whose verb must be named (§3.5), is within one of the flow's bounds,
by effect, scope and place, and named by its scope where it must be, or it is refused
(error code `refused`), whatever the actor may do outside the flow. A flow without
bounds only reads.

10.3 A verb that is the person's own (§3.4) is refused in a flow, and so is a request
for another flow.

10.4 The system asks once, before the flow begins, where it knows that a request
within the bounds would ask (§5.3), and where whoever asks for the flow wants it
asked. The question says what the flow is for, its bounds, how many requests it makes
at most, and who asked; whoever answers can read the code whole. The answer holds for
the flow of this name with these `args`, `may` and `limits`, for this one time and for
as many requests as its `requests`, and for no other flow: with one byte of any of
these changed it is asked again. A grant that lets its actor ask for flows (§5.5) is no
answer to one. The answer holds for what the flow asks for, and not for what its actor
asks for beside it: which is which the system knows by itself, and not by what the
actor says.

10.5 A request in a flow that asks (§3.2) and is within what was answered runs, once,
and as the code made it: where the actor does the requests of its own flow, the system
holds what it is asked against what the code asked for, by verb, place and arguments,
and what is not that, or cannot be held against it, is asked about as a request made
alone. One that asks for another reason is not waited for: it ends with exit code 2 and
`needs-answer`, and the code goes on or ends; where the flow was not asked about,
`next` has the request that asks about the whole of it.

10.6 What the code returns is the flow's result, with exit code 0. An error the code
does not catch ends the flow with 1; one with `needs-answer`, with 2. When a limit is
reached or the flow is stopped (§5.11), the request in hand ends as it would alone,
and no other begins.

10.7 A flow is not a transaction, and what it did is not taken back when it fails.
Its result has `did`: in their order the requests that were no `read`, each with
`verb`, `request`, `effect` and `exitCode`, and, where the system can take it back,
`undo`, a complete request.

10.8 A flow MAY be tried: a `read` runs, and of any other request the system records
what would be asked and gives an empty result. From the first such request on the
code may go another way than it would, and the report says so.

10.9 Where something in a flow came from outside (§5.14), its actor has read it, and
the flow's result is content (§6.8).

10.10 Each request is recorded as one made alone is, with the flow's name and its
place in the flow; the code is kept for as long as those records.

10.11 The code is TypeScript whose types can be left out: what remains is ECMAScript
2023. It has the language, `args`, `print`, `wait` and the verbs, and no files, no
network, no variables of the environment, no `import` and no `eval`. A verb
`notes.delete` is `await notes.delete(id, { yes: true })`: its arguments by position,
its options as one object after them, a word joined by `-` written `fooBar`. What a
verb gives is a value of its `result` (§4). An error has `code`, `hint` and `next`
(§6). Types are not checked when a flow runs.

10.12 The verbs as TypeScript declares them follow from their description (§4):
`openas::aflow::declaration` writes them.

10.13 Conformance: `openas::aflow::check(decides)` holds that a system's decisions
refuse what is beyond a flow's bounds (10.2), what is the person's own (10.3) and
what exceeds its number of requests (10.6), and let nothing that asks run without the
answer to that flow (10.5).
