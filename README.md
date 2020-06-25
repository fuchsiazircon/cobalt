# Cobalt: Telemetry with built-in privacy

Cobalt is a pipeline for collecting metrics data from user-owned devices in the
field and producing aggregated reports.

Cobalt includes a suite of features for preserving user privacy and anonymity
while giving product owners the data they need to improve their products:

- **Local Differential Privacy.** If you enable it, Cobalt can add random
noise on the client during metrics collection.
- **Shuffling.** Our pipeline shuffles the collected records to break
linkability. This also amplifies the level of differential privacy.
- ** No IDs.** Cobalt does not use device IDs or user IDs; not even pseudonymous
IDs.
- **No exact timestamps.** Cobalt uses day and hour stamps only.
- **Only standard metric types.** Not arbitrary protocol buffers.
- **No ad-hoc, post-facto querying.** Whereas on other telemetry systems
standard practice is to *"collect now; ask questions later"*, with Cobalt the
analyst must think in advance about what aggregations they wish to report and
predeclare reports.
- **Only aggregated data is released.** It is not possible to query the raw
collected data.

[TOC]

## Cobalt Core
The code in the git repo at `https://fuchsia.googlesource.com/cobalt` is
known as **Cobalt Core**. It contains:

- The core client-side libraries:
  - Logging interface
  - Local aggregation
  - Privacy encoding
  - Local data storage
  - Upload orchestration
- Protocol buffers for the registry and data transport
- The registry parser
- A test application

In order to have a working Cobalt system you need to also have
- A server-side implementation of the Cobalt pipeline including a *Shuffler*
and *Analyzers* (aka *Report-Generators*.).
  - There is one of those running at Google with code in the internal Google
    repository.
  - As of this writing that is the only server-side implementation of the Cobalt
    pipeline.
- An *embedding* of Cobalt Core into a client-side platform to facilitate
instrumenting the code-to-be-measured with calls to Cobalt's *Logger* interface.
  - There is one of those in the *Fuchsia* operating system at
    [//src/cobalt](https://fuchsia.googlesource.com/fuchsia/+/refs/heads/master/src/cobalt/).
  - If you have a fuchsia checkout, you will find a copy of Cobalt core has
    been pulled in at `//third_party/cobalt`.
  - As of this writing, Fuchsia is the only embedding of Cobalt core.

This document describes how to develop, build and test Cobalt Core independently
of Fuchsia or any other embedding and independently of Google internal code
or any other implementation of a server-side pipeline.

## Requirements
  1. We have only tested the stand-alone Cobalt core build on Linux. You may or
  may not have success on other systems.
  2. Python version at least 2.7
  3. Git

## Fetch the code
For example via
* `git clone https://fuchsia.googlesource.com/cobalt`
* `cd cobalt`

## Run setup
 `./cobaltb.py setup`. This will take a few minutes the first time. It does
 the following:
  * Fetches third party code into the `third_party` dir via git submodules.
  * Fetches the sysroot and puts it in the `sysroot` dir. This uses a tool
  called `cipd` or *Chrome Infrastructure Package Deployer*.

## cobaltb.py
The Python script `cobaltb.py` in the root directory is used to orchestrate
building and testing Cobalt. It was already
used above in `./cobaltb.py setup`.

* `./cobaltb.py -h` for general help
* `cobaltb.py <command> -h` for help on a command
* `cobaltb.py <command> <subcommand> -h` for help on a sub-command

### The --verbose flag
If you pass the flag `--verbose` to various `cobaltb.py` commands you will see
more verbose output. Pass it multiple times to increase the verbosity
further.

## Build
  * `./cobaltb.py build`

The Cobalt build uses GN and ninja.

## Test
  * `./cobaltb.py test`

## Linting
  * `./cobaltb.py lint`

See: [clang-tidy](docs/clang-tidy.md) for an explanation of clang-tidy configuration options.

## Contributing
Cobalt uses the Gerrit code review tool. See the
[submitting-changes](https://fuchsia.googlesource.com/docs/+/master/CONTRIBUTING.md#submitting-changes)
section of the Fuchsia contributing doc for more info about using Gerrit.
But note that the stand-alone Cobalt build currently does not use Jiri.
Use the command `git push origin HEAD:refs/for/master`. Also the other sections
of that document are not relevant to stand-alone Cobalt.
