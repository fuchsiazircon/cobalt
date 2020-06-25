# Cobalt: Telemetry with built-in privacy

[TOC]

## Overview
Cobalt is a pipeline for collecting metrics data from user-owned devices in the
field and producing aggregated reports.

Cobalt includes a suite of features for preserving user privacy and anonymity
while giving product owners the data they need to improve their products:

- **Local Differential Privacy.** If you enable it, Cobalt can add random
noise on the client during metrics collection.
- **Shuffling.** Our pipeline shuffles the collected records to break
linkability. This also amplifies the level of differential privacy.
- **No IDs.** Cobalt does not use device IDs or user IDs; not even pseudonymous
IDs.
- **No exact timestamps.** Cobalt uses day and hour stamps only.
- **Only standard metric types.** Not arbitrary protocol buffers.
- **No ad-hoc, post-facto querying.** Whereas on other telemetry systems
standard practice is to *"collect now; ask questions later"*, with Cobalt the
analyst must think in advance about what aggregations they wish to report and
predeclare reports.
- **Only aggregated data is released.** It is not possible to query the raw
collected data.

## Cobalt Core
The code in the git repo at
[https://fuchsia.googlesource.com/cobalt](https://fuchsia.googlesource.com/cobalt)
is known as **Cobalt Core**. It contains:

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
    pipeline. That means that the Cobalt pipeline is currently only usable
    by Google developers (because other developers wouldn't be able to see
    the generated reports.)
- An *embedding* of Cobalt Core into a client-side platform to facilitate
instrumenting the code-to-be-measured with calls to Cobalt's *Logger* interface.
  - There is one of those in the *Fuchsia* operating system at
    [//src/cobalt](https://fuchsia.googlesource.com/fuchsia/+/refs/heads/master/src/cobalt/).
  - If you have a Fuchsia checkout, you will find a copy of Cobalt core has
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
 ```git clone https://fuchsia.googlesource.com/cobalt```
 ```cd cobalt```

## Run setup
 ```./cobaltb.py setup```
 This will take a few minutes the first time. It does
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

## Build
  ```./cobaltb.py build```

The Cobalt build uses GN and ninja.

## Test
  ```./cobaltb.py test```

## Linting
  ```./cobaltb.py lint```

See: [clang-tidy](docs/clang-tidy.md) for an explanation of clang-tidy configuration options.

## Contributing
Cobalt uses the [Gerrit](https://fuchsia-review.googlesource.com/)
code review tool.

### Generate a cookie
Do the following:

- Log into [Gerrit](https://fuchsia-review.googlesource.com/)
- Go to [https://fuchsia.googlesource.com/](https://fuchsia.googlesource.com/)
- At the top of the page, click **Generate Password**.
- Copy the generated code and run it in a terminal of your workstation

### Create a change in Gerrit
To create a [change](https://gerrit-review.googlesource.com/Documentation/concept-changes.html)
in Gerrit do the following:

- Go to your Cobalt core directory, for example:
```cd ~/cobalt```
- Create a new branch:
```
git checkout -b <branch_name>
```
- Create or edit files in the new branch.
- Add the updated files:
```git add <files>```
- Commit the updated files and write a change message.
``` git commit```
- Upload the commit to Gerrit:
```git push origin HEAD:refs/for/master```

See the [Gerrit documentation](https://gerrit-documentation.storage.googleapis.com/Documentation/2.12.3/intro-user.html#upload-change) for more information.

### Create and upload a patch
After creating a change, to upload a patch to your change, do the following:

- Create or edit files in the same branch.
- Add the updated files:
```git add <files>```
- Include the patch in the same commit using the `--amend` option:
```git commit --amend```
- Upload the patch to Gerrit:
```git push origin HEAD:refs/for/master```


