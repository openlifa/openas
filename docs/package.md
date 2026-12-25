# The package

What a program imports of this package, and how it is checked that a source and an archive of it give the same.

## Public C++ entry points

- `import openas;` keeps the actor, effect, grant and envelope API.
- `import openas.conformance;` checks a system description, actor or grant
  against the same specification implementation.
- `import openas.sdk;` re-exports both for clients that want the complete SDK.

The SDK module is the explicit `[lib]` interface root. It is only an acyclic
aggregation: the existing modules and their type identities do not change,
and no checker or protocol rules are duplicated. In particular, the core
module does not import its own conformance client. No additional package or
build-program stage is needed.

Source and archive consumers see these same public entry points from 0.2.1
on; the indexed 0.2.0 archive predates the SDK root and stays as it is. The
standard's version is 0.2 in both, and what a run does is unchanged. A core-API
consumer need only import `openas`; that is not a claim that conformance source
files are pruned from this package's build.

Run the distribution regression without a GUI (Python 3.12+ and mcpp):

```sh
python3 tools/check-distribution.py --output target/distribution.report.openas.json
```

The checker works in temporary producer/consumer projects, leaving the source
checkout and its lock untouched. It builds a real static archive, unpacks it,
then builds and executes separate source, archive, core-API and SDK-API
consumers. Both positive authorization/conformance cases and invalid inputs
are checked. The archive must contain interfaces and compiled implementation,
not `.cpp` sources; packed consumers must not compile the producer's original
sources. A private-module warning is a failure. The JSON report and logs
identify each command and its result; nonzero exit means incomplete validation.
Use `--keep-work` for compiler/graph inspection, and rerun after correcting a
failed declaration. This is a library distribution check, not an installation,
release or remote permission change.
