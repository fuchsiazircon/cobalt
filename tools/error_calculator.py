#!/usr/bin/env python3

# Copyright 2020 The Fuchsia Authors. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""This script is used to run the error_calculator binary.

  ./error_calculator.py 1 657579885 14 1

If running from a cobalt checkout within fuchsia/third_party append the
'--fuchsia' flag. This ensures that the correct binary is used based on the
local build configuration.

This script looks for a serialized proto of the registry at the location
specified by --registry_proto. If no file is found, the script attempts to
generate it by running the config parser.
"""

import subprocess
import os
import argparse
import sys

THIS_DIR = os.path.abspath(os.path.dirname(__file__))
COBALT_ROOT_DIR = os.path.abspath(os.path.join(THIS_DIR, '..'))
PRIVACY_PARAMS = os.path.join(COBALT_ROOT_DIR, 'src', 'algorithms', 'privacy',
                              'data', 'privacy_encoding_params')
REGISTRY_PROTO_DEFAULT = os.path.join(COBALT_ROOT_DIR, 'out', 'registry.pb')
POPULATION_DEFAULT = 100000


def estimate(bin_dir, args, config_dir):
  calculator_binary = os.path.join(bin_dir, 'error_calculator')
  _validate_args(args)

  if not os.path.exists(args.registry_proto):
    print('No serialized proto found at %s' % args.registry_proto)
    registry_parser = os.path.join(bin_dir, 'config_parser')
    _parse_registry(registry_parser, config_dir, args.registry_proto)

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


def _parse_registry(parser, src, out):
  print('Generating registry binary.')
  subprocess.check_call([
      parser, '--output_file', out, '--config_dir', src,
      '--privacy_encoding_params_file', PRIVACY_PARAMS
  ])
  if not os.path.exists(out):
    sys.exit(
        'Generation failed. Run \'config_parser --out_filename %s\' and try again.'
        % out)
  print('Wrote binary encoding of registry to %s.\n' % out)


def _validate_args(args):
  if args.registry_proto == None:
    sys.exit('--registry_proto is required')
  if args.population == None:
    sys.exit('--population flag is required')


def _fuchsia_relative_dirs():
  out = subprocess.check_output(['fx', 'get-build-dir'])
  out_dir = out.decode('utf-8').rstrip()
  build_dir = os.path.join(out_dir, 'host_x64')
  build_string = 'fx build'
  config_dir = os.path.abspath(
      os.path.join(out_dir, '..', '..', 'third_party', 'cobalt_config'))
  return build_dir, config_dir


def _cobalt_relative_dirs():
  build_dir = os.path.join(COBALT_ROOT_DIR, 'out')
  config_dir = os.path.abspath(
      os.path.join(COBALT_ROOT_DIR, 'third_party', 'cobalt_config'))
  return build_dir, config_dir


if __name__ == '__main__':
  parser = argparse.ArgumentParser()
  add_parse_args(parser)
  parser.add_argument(
      '--fuchsia',
      help='Use default paths for the fuchsia build.',
      action='store_true')
  args = parser.parse_args()

  if args.fuchsia:
    build_dir, config_dir = _fuchsia_relative_dirs()
    build_string = 'fx build'
  else:
    build_dir, config_dir = _cobalt_relative_dirs()
    build_string = 'cobaltb.py build'

  if not os.path.exists(build_dir):
    sys.exit('Build directory not found: %s.\nRun \'%s\' and try again.' %
             (build_dir, build_string))
  if not os.path.exists(config_dir):
    sys.exit('Cobalt config not found: %s.' % config_dir)

  estimate(build_dir, args, config_dir=config_dir)
