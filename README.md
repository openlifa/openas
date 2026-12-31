# openas

Actors and what they do with a system: who did it and for whom, what effect it has, who may do it without asking, and
how a run is reported.

A standard of [OpenLifa](https://github.com/openlifa), for people, agents, programs and services alike. The
specification, and its rules as C++ modules. Used by [openmui](https://github.com/openlifa/openmui) and
[Luban OS](https://github.com/luban-os/luban).

[![CI](https://github.com/openlifa/openas/actions/workflows/ci.yml/badge.svg?event=pull_request)](https://github.com/openlifa/openas/actions/workflows/ci.yml)
[![spec](https://img.shields.io/badge/spec-0.5%20draft-blue)](SPEC.md)
[![mcpp-index](https://img.shields.io/badge/mcpp--index-openlifa.openas%200.4.0-orange)](https://github.com/mcpplibs/mcpp-index)
[![code](https://img.shields.io/badge/code-Apache--2.0-green)](LICENSE)
[![text](https://img.shields.io/badge/text-CC%20BY--SA%204.0-lightgrey)](LICENSE-SPEC)

```cpp
import openas;                    // [dependencies] openlifa.openas = "0.4.0"

auto alice = *openas::parse("person:alice");
auto agent = openas::delegate(alice, openas::Kind::agent, "claude");
openas::format(agent);            // "agent:claude;via=person:alice"

openas::Verb drop{.name = "notes.delete", .summary = "Delete a note", .effect = openas::Effect::irreversible};
openas::Grant grant = *openas::parse_grant("agent:claude;via=person:alice=irreversible@notes.*");
openas::decide(drop, agent, false, {}, {&grant, 1});   // Decision::run; without the grant, ask
```

| Path | What it holds |
|---|---|
| [SPEC.md](SPEC.md) | the specification (normative): actors, effects, verbs, grants, the envelope of a report, tokens, action flows |
| [src/](src/) | the modules: `openas`, `openas.conformance`, and both as `openas.sdk` ([the package](docs/package.md)); `openas.aflow` with the feature `aflow` |

## What it is not

- Not a proof of who somebody is: a system says how it knows an actor, and across systems
  [openself](https://github.com/openlifa/openself) proves a name.
- Not what holds a program: it decides what may be done; an environment keeps it from doing the rest.

## Build and test

```bash
mcpp test --features aflow
```

## License

The code is [Apache-2.0](LICENSE), the specification's text [CC BY-SA 4.0](LICENSE-SPEC).
Copyright 2026 OpenLifa & Sunrisepeak.
