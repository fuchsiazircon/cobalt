#!/usr/bin/env python3
# Copyright 2020 The Fuchsia Authors. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Checks the visibility of all cobalt gn targets"""

import subprocess
import re
import os

# Find the root directory of the cobalt core repository (One directory up from the tools/ directory)
cobalt_root = os.path.abspath(
    os.path.join(os.path.join(os.path.dirname(__file__), '..')))

ALLOWED_USES = {
    'src/bin/test_app/test_app_test.cc': {
        'absl::Base64Unescape': 1,
    },
    'src/lib/clearcut/uploader.cc': {
        'absl::CEscape': 2,
    },
    'src/lib/util/consistent_proto_store.cc': {
        'absl::StrCat': 4,
    },
    'src/lib/util/file_system.cc': {
        'absl::StrCat': 1,
    },
    'src/lib/util/file_util.cc': {
        'absl::StripAsciiWhitespace': 1,
        'absl::ascii_isxdigit': 1,
        'absl::HexStringToBytes': 1,
    },
    'src/lib/util/file_util_test.cc': {
        'absl::StrCat': 16,
    },
    'src/lib/util/proto_util.cc': {
        'absl::Base64Escape': 1,
    },
    'src/local_aggregation_1_1/aggregation_procedures/aggregation_procedure.h':
        {
            'absl::StrCat': 1,
        },
    'src/local_aggregation_1_1/local_aggregate_storage/delayed_local_aggregate_storage.cc':
        {
            'absl::StrCat': 2,
        },
    'src/local_aggregation_1_1/local_aggregate_storage/delayed_local_aggregate_storage_test.cc':
        {
            'absl::Base64Unescape': 1,
        },
    'src/local_aggregation_1_1/local_aggregate_storage/immediate_local_aggregate_storage.cc':
        {
            'absl::StrCat': 11,
            'absl::SimpleAtoi': 3,
        },
    'src/local_aggregation_1_1/local_aggregate_storage/immediate_local_aggregate_storage_test.cc':
        {
            'absl::Base64Unescape': 1,
            'absl::StrCat': 14,
        },
    'src/local_aggregation_1_1/local_aggregation_test.cc': {
        'absl::Base64Unescape': 1,
        'absl::StrCat': 14,
    },
    'src/local_aggregation_1_1/observation_generator.cc': {
        'absl::StrCat': 1,
    },
    'src/local_aggregation_1_1/observation_generator_test.cc': {
        'absl::Base64Unescape': 1,
    },
    'src/logger/encoder_test.cc': {
        'absl::Base64Unescape': 1,
    },
    'src/logger/event_record.h': {
        'absl::StrCat': 1,
    },
    'src/logger/project_context_factory.cc': {
        'absl::Base64Unescape': 1,
    },
    'src/logger/project_context_factory_test.cc': {
        'absl::Base64Unescape': 1,
    },
    'src/logger/project_context_test.cc': {
        'absl::Base64Unescape': 1,
    },
    'src/pb/metadata_builder_test.cc': {
        'absl::StrCat': 3,
    },
    'src/public/cobalt_service_test.cc': {
        'absl::Base64Unescape': 2,
    },
    'src/registry/project_configs.cc': {
        'absl::Base64Unescape': 1,
    },
    'src/registry/project_configs_test.cc': {
        'absl::Base64Escape': 1,
    },
    'src/system_data/client_secret.cc': {
        'absl::Base64Unescape': 1,
        'absl::Base64Escape': 1,
    },
    'src/uploader/shipping_manager_test.cc': {
        'absl::StrCat': 2,
    },
}


def main():
  p = subprocess.Popen(['git', 'ls-files'],
                       cwd=cobalt_root,
                       stdout=subprocess.PIPE)
  out, err = p.communicate()

  if p.returncode != 0:
    print(f'Received non-zero return code ({p.returncode})')
    print(out.decode())
    return 1

  errors = 0
  all_uses = {}
  absl_pattern = re.compile(r'absl::[a-zA-Z0-9_]+')
  data = out.decode().split('\n')
  for file in data:
    if not file.endswith('.cc') and not file.endswith('.h'):
      continue
    uses = {}
    with open(os.path.join(cobalt_root, file)) as f:
      for match in re.findall(absl_pattern, f.read()):
        if match not in uses:
          uses[match] = 0
        uses[match] += 1
    all_uses[file] = uses

  for filename, uses in all_uses.items():
    if len(uses) == 0:
      if filename in ALLOWED_USES:
        print(
            f'{filename}: No uses of absl detected. Please remove it from ALLOWED_USES in tools/lint_absl_usage.py'
        )
        errors += 1
      continue

    if filename not in ALLOWED_USES:
      print(f'{filename}: Detected use of absl in non-whitelisted file.')
      errors += 1
      continue

    for symbol, max_allowed in ALLOWED_USES[filename].items():
      if symbol not in uses:
        print(
            f'{filename}: Symbol {symbol} not detected. Please remove it from ALLOWED_USES in tools/lint_absl_usage.py'
        )
        errors += 1
        continue

      if uses[symbol] > max_allowed:
        print(
            f'{filename}: Too many uses of {symbol} detected. ({max_allowed} allowed, saw {uses[symbol]})'
        )
        errors += 1

      if uses[symbol] < max_allowed:
        # This is not currently considered an error.
        print(
            f'{filename}: Uses of {symbol} less than max allowed. ({max_allowed} allowed, saw {uses[symbol]})'
        )

    for symbol, found in uses.items():
      if symbol in ALLOWED_USES[filename]:
        # Handled above
        continue

      print(
          f'{filename}: Found {found} instance{"s" if found > 1 else ""} of {symbol}, without a whitelist ently in ALLOWED_USES in tools/lint_absl_usage.py'
      )
      errors += 1

  return errors


if __name__ == '__main__':
  exit(main())
