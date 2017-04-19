# Cobalt
An extensible, privacy-preserving, user-data analysis pipeline.
[go/cobalt-for-privacy](https://goto.google.com/cobalt-for-privacy)

## Requirements
  1. We only develop on Ubuntu Linux. You may or may not have success on other
  systems.
  2. Python 2.7

## One-time setup
* Fetch the code, for example via
`git clone https://fuchsia.googlesource.com/cobalt`

* Run `cobaltb.py setup`.
  * This will set up the git submodules and will download dependencies into the
  sysroot directory.

## Orchestration Script
The Python script cobaltb.py in the root directory is used to orchestrate
building, testing
and deploying to Google Container Engine. (It was already used above for
one-time setup.)

* `cobaltb.py -h` for general help
* `cobaltb.py <command> -h` for help on a command
* `cobaltb.py <command> <subcommand> -h` for help on a sub-command

## Build
  * `cobaltb.py clean`
  * `cobaltb.py build`

## Run the Tests
  * `cobaltb.py test` This runs the whole suite of tests finally running the
  the end-to-end test
  * It is possible to run subsets of the tests by passing the `--tests=`
  argument.
  * See `cobaltb.py test -h`

### The end-to-end test
 `cobaltb.py test --tests=e2e --verbose --verbose --verbose`
This stands up a complete Cobalt system running locally:
* An instance of Bigtable Emulator
* The Shuffler
* The Analyzer Service
* The Report Master Service

It then uses the the `test app` to send Observations to the Shuffler, uses the
`observation querier` to wait until the Observations have arrived at the
Analyzer, uses the `report client` library to generate a report and
wait for the report to complete, and finally checks the result of the report.

The code for the end-to-end test is written in Go and is in the
`end_to_end_tests/src` directory.

## Running the Demo Manually
You can run a complete Cobalt system locally (for example in order to give a
demo) as follows. Open seven different command-line console windows and run the
following commands in each one respectively:
* `./cobaltb.py start bigtable_emulator`
* ` ./cobaltb.py start analyzer_service`
*  ` ./cobaltb.py start shuffler`
*  `./cobaltb.py start report_master`
*  ` ./cobaltb.py start test_app`
*  `./cobaltb.py start observation_querier`
*  `./tools/demo/demo_reporter.py`

It is a good idea to label the tabs so you can keep track of them.

Instead of the last command `./tools/demo/demo_reporter.py` you could do
`./cobaltb.py start report_client`.
The script `demo_reporter.py` invokes the `report_client` but it has been
custom tailored for a demo: Whereas `report_client` is a generic tool,
`demo_reporter.py` knows specifically which metrics, encodings and reports are
being used for the demo and it knows how to generate a visualization of the
Basic Rappor report.

Note that the `./cobaltb.py start` command automatically sets the flag `-v=3`
on all of the started processes. This sets the virtual logging level to 3.
This virtual logging level has been specifically designed to give interesting
output during a demo. For example the Analyzer service will log each time it
receives a batch of Observations.

To perform the demo follow these steps.

* Use the test_app to send Forculus Observations through the Shuffler to the
Analyzer
  * `encode 19 www.AAAA`
  * `encode 20 www.BBBB`
  * `send`
  * See that the Shuffler says it received the Observations but it has not yet
  forwarded them to the Analyzer because the number of Observations have not
  yet crossed the Shuffler's threshold (100).
  * `encode 100 www.CCCC`
  * `send`
  * See that the Shuffler says it received another batch of Observations and
  that it has now forwarded all of the Observations to the Analyzer
  * See that the Analyzer says it has received the Observations

* Use the observation_querier to inspect the state of the Observation store.
  * `query 50`
  * See the debug output that shows the Forculus Observations

* Use the demo_reporter to generate a report
  * Type `1` to run the Forculus report demo
  * See that the strings that were encoded at least the Forculus threshold (20)
  times have been decrypted and the others have not.

* Use the test_app to send Basic RAPPOR Observations through the Shuffler to the
Analyzer
  * `set metric 2`
  * `set encoding 2`
  * `encode 500 11`
  * `encode 1000 12`
  * `encode 500 1`
  * `send`
  * See that the Shuffler says it received the Observations and forwarded them
  to the Analyzer.
  * See that the Analyzer says it received the Observations.

* Use the observation_querier to inspect the state of the Observation store.
  * `set metric 2`
  * `query 50`
  * See the debug output that shows the Basic RAPPOR Observations

* Use the demo_reporter to generate a report
  * Type `2` to run the Forculus report demo
  * Open the displayed URL in your browser and see the visualization.

# Using Cloud Bigtable
You can use [Cloud Bigtable](https://cloud.google.com/bigtable/) instead of a
local instance of the Bigtable Emulator for
* Running some of the unit tests
* Doing the manual demo
* Running the end-to-end test

In this section we describe a configuration in which the Cobalt processes are
running locally but connect
to Cloud Bigtable. In a later section we describe how to run the Cobalt
processes themselves on Google Container Engine.

## One-time setup for using Cloud Bigtable

### Google Cloud Project
You will need a Google Cloud project in which to create an instance of Cloud
Bigtable and also in which to create an instance of Google Container Engine if
you wish to do that later. Create a new one or use an existing one. You will
need to enable billing. If you are a member of the core Cobalt team you can
request access to our
[shared project](https://console.cloud.google.com/home/dashboard?project=google.com:shuffler-test).

### Create an instance of Cloud Bigtable
Navigate to the Bigtable section of the Cloud console and click
*Create Instance*.

### Install a Service Account Credential
You must install a Service Account Credential on your computer in order for the
Cobalt code running on your computer to be able to access Cloud Bigtable.

* Go to the
[Credentials page](https://cloud.google.com/storage/docs/authentication#generating-a-private-key)
of your Cloud project. Here is [the link](https://pantheon.corp.google.com/apis/credentials?debugUI=DEVELOPERS&project=google.com:shuffler-test) for the core
Cobalt team's shared project.
* Click `Create Credentials`
* Select `Service Account Key` as the type of key
* In the Service Account dropdown select `New Service Account` and assign your
service account any name.
* Select `JSON` as the key type
* Click `Create`
* A JSON file containing the credentials will be generated and downloaded to
your computer. Save it anywhere.
* Rename and move the JSON file. You must name the file exactly
`service_account_credentials.json` and you must put
the file in the Cobalt source root directory (next to this README file.)
* cobaltb.py sets the environment variable `GOOGLE_APPLICATION_CREDENTIALS` to
the path to that file. This is necessary for the gRPC C++ code linked with
Cobalt to find the credential at run-time.

*Note:* An alternative solution is to use oauth tokens in order to authenticate
your computer to Google Cloud Bigtable. However at this time there seems to be a
[bug](https://github.com/grpc/grpc/issues/7131) that is preventing this from
working. The symptom is you will see the following error message:
` assertion failed: deadline.clock_type == g_clock_type`.
If you see this error message it means that the oauth flow is being attempted
and has hit this bug. This happens if the gRPC code is
not able to use the service account credential located at
`GOOGLE_APPLICATION_CREDENTIALS`.


## Cloud Bigtable tests
These are a set of gunit tests that run locally but use Cloud Bigtable. These
tests are not run automatically, they are not run on the continuous integration
machine and they are not run if you type `./cobaltb.py test --tests=all`.
Instead you must explicitly invoke them. See below for the command line.



If you want, it is possible to use a different Google Cloud project besides Cobalt's testing project.
Follow all the same steps above using any project. Then later you will have to pass the command-line
flag `--bigtable_project_name` with the name of your project.

**Every-time setup** You will also need to create your own personal instance of Cloud Bigtable within
the Google Cloud project for which you created credentials above. Because it costs our cost center
money to have have an instance of Google Cloud Bigtable running, we recommend not leaving your personal
instance running all the time. We recommend creating an instance when you want to test with it and
then deleting it when you are done.

* Go to the [Bigtable instance creation page](https://pantheon.corp.google.com/bigtable/instances?project=google.com:shuffler-test)
of Cobalt's testing Google Cloud project, or the project for which you created credentials above.
* Select `CREATE INSTANCE`
* Name your instance whatever you would like
* Important: Please select **Development** and not *Production*. This is one-third the cost.
* Now run `./cobaltb.py test --tests=cloud_bt --bigtable_instance_name=<your-personal-instance>`
* You can also pass the flag `--bigtable_project_name=<your-project-name>` if you want to use a different project.
* If you don't plan to use your instance for a few days please delete it and then recreate another one later.


## Running the Analyzer Service Locally

You can run the Analyzer Service locally using an in-memory data store as follows:

* Let `<root>` be the root of your Cobalt installation.

* `export LD_LIBRARY_PATH=<root>/sysroot/lib`

* `./out/analyzer/analyzer -for_testing_only_use_memstore -port=8080 -cobalt_config_dir="config/demo" -logtostderr`

## Bigtable emulator

You can run the analyzer locally using the Bigtable emulator as follows.  Start
the Bigtable emulator:

* `./sysroot/gcloud/google-cloud-sdk/platform/bigtable-emulator/cbtemulator`

In a separate console run:

* `export LD_LIBRARY_PATH=<root>/sysroot/lib`

* `./out/analyzer/analyzer -for_testing_only_use_bigtable_emulator -port=8080 -cobalt_config_dir="config/demo" -logtostderr`

## Shuffler

 You can run the shuffler locally as follows:

* `/out/shuffler/shuffler -logtostderr -config_file out/config/shuffler_default.conf -batch_size 100 -vmodule=receiver=2,dispatcher=1,store=2`


## cgen: Cobalt gRPC generator

The following example sends a single RPC containing an ObservationBatch with 200
Observations to an Analyzer running locally on port 8080:

* `export LD_LIBRARY_PATH=<root>/sysroot/lib`

* `./out/tools/cgen -analyzer_uri="localhost:8080" -num_observations=200`

The following example sends the RPC instead to the shuffler running locally on port 50051:


* `./out/tools/cgen -analyzer_uri="localhost:8080" -shuffler_uri="localhost:50051" -num_observations=200`

## Google Container Engine (GCE)

The cobaltb.py tool is also a helper to interact with GCE.  The following
commands are supported:

gce\_build   - Build the docker images for use on GCE.

gce\_push    - Publish the built docker images to the GCE repository.

gce\_start   - Start the cobalt components.  To see the external IP of services
               run, for example: kubectl get service analyzer

gce\_stop    - Stops the cobalt components.

## GCE Prerequisites

* sudo apt-get install docker-engine

* sudo usermod -aG docker
  * You'll have to login again to be added to the docker group.

* Install gcloud: https://cloud.google.com/sdk/

* gcloud init

* gcloud components install kubectl

## GCE Authentication

Tasks like gce\_start, gce\_stop or running the Analyzer outside of GCE require
setting the environment variable GOOGLE\_APPLICATION\_CREDENTIALS to point to
the JSON file containing credentials.  Follow the instructions of step "1." of
"How the Application Default Credentials work" from:

<https://developers.google.com/identity/protocols/application-default-credentials>

## sysroot (Cobalt's dependencies)

All of Cobalt's dependencies (both compile and run-time) are installed in the
sysroot directory using the `setup.sh` script.  To avoid having to compile the
dependencies every time, a packaged binary version of sysroot is stored on
Google storage.  `cobaltb.py setup` will download the pre-built sysroot from
Google storage.

To upload a new version of sysroot on Google storage do the following:

* `rm -fr sysroot`
* `./setup.sh -u`
* Edit setup.sh and modify VERSION to have the SHA of the new sysroot.
