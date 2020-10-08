#!/usr/bin/env python3

# Copyright 2020 The Fuchsia Authors. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""This script is used to roll cobalt's submodules to match those used in Fuchsia.

With a clean checkout, updating the submodules should be as simple as:

  ./cobaltb.py update_submodules --make_commit

This will update all of the submodules to match those used in Fuchsia, and then
if there are any changes, will add them all to a commit that you can then upload
to Gerrit.

If you omit the '--make_commit' flag, then the commit will not be generated, but
a suggested commit message will be printed out at the end of the command.
"""

import subprocess
import os
import argparse
import sys

THIS_DIR = os.path.abspath(os.path.dirname(__file__))
COBALT_ROOT_DIR = os.path.abspath(os.path.join(THIS_DIR, '..'))
PRIVACY_PARAMS = os.path.join(COBALT_ROOT_DIR, 'src', 'algorithms', 'privacy',
                              'data', 'privacy_encoding_params')
REGISTRY_PROTO_DEFAULT = os.path.join(COBALT_ROOT_DIR, 'out', 'registry.proto')
POPULATION_DEFAULT = 100000


def estimate(calculator_binary, args):
  _validate_args(args)
  error_args = [
      '-registry_proto', args.registry_proto, '--privacy_params',
      PRIVACY_PARAMS, '--population',
      str(args.population)
  ]
  if args.epsilon:
    error_args = error_args + ['--epsilon', str(args.epsilon)]
  error_args = error_args + [
      str(args.customer_id),
      str(args.project_id),
      str(args.metric_id),
      str(args.report_id)
  ]
  subprocess.check_call([calculator_binary] + error_args)


def add_parse_args(parser):
  parser.add_argument(
      '--registry_proto',
      help='Set a specific filepath for the binary encoding of the Cobalt Registry. Default: %s'
      % REGISTRY_PROTO_DEFAULT,
      default=REGISTRY_PROTO_DEFAULT)
  parser.add_argument(
      '--population',
      help='Expected number of devices contributing to the report. Default: %s'
      % POPULATION_DEFAULT,
      default=POPULATION_DEFAULT)
  parser.add_argument(
      '--epsilon',
      help='If set, estimates the error using the specified epsilon value.')
  parser.add_argument(
      'customer_id', help='a report\'s parent customer id', type=int)
  parser.add_argument(
      'project_id', help='a report\'s parent project id.', type=int)
  parser.add_argument(
      'metric_id', help='a report\'s parent metric id.', type=int)
  parser.add_argument(
      'report_id', help='a report\'s parent report id.', type=int)


def _validate_args(args):
  if args.registry_proto == None:
    sys.exit('--registry_proto is required')
  if args.population == None:
    sys.exit('--population flag is required')
  if not os.path.exists(args.registry_proto):
    sys.exit(
        'No serialized proto found. Try running \'config_parser --out_filename %s\' and try again.'
        % args.registry_proto)


def _locate_binary(is_fuchsia):
  if is_fuchsia:
    out = subprocess.check_output(['fx', 'get-build-dir'])
    out_dir = out.decode('utf-8').rstrip()
    build_dir = os.path.join(out_dir, 'host_x64')
    build_string = 'fx build'
  else:
    build_dir = os.path.join(COBALT_ROOT_DIR, 'out')
    build_string = 'cobaltb.py build'

  binary = os.path.join(build_dir, 'error_calculator')
  if not os.path.exists(binary):
    sys.exit(
        'Error Calculator binary not found: %s.\nRun \'%s\' and try again.' %
        (binary, build_string))
  return binary


if __name__ == '__main__':
  parser = argparse.ArgumentParser()
  add_parse_args(parser)
  parser.add_argument(
      '--fuchsia',
      help='Use default paths for the fuchsia build.',
      action='store_true')
  args = parser.parse_args()

  error_calculator_binary = _locate_binary(args.fuchsia)
  estimate(error_calculator_binary, args)
