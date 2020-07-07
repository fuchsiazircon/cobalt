#!/usr/bin/env python
# Copyright 2020 The Fuchsia Authors. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.
"""Checks the visibility of all cobalt gn targets"""

from __future__ import print_function

import subprocess
import json
import os

global_visibility_whitelist = ['//src/public', '//src/lib/client']


def main(only_directories=[], all_files=False):
  p = subprocess.Popen(
      ['gn', 'desc', 'out', '//src/*', 'visibility', '--format=json'],
      stdout=subprocess.PIPE)
  out, err = p.communicate()

  if p.returncode != 0:
    print('Received non-zero return code (%s)' % p.returncode)
    print(out)
    return 1

  data = json.loads(out)

  globally_visibile = []
  out_of_tree_visibility = {}

  for target, attributes in data.items():
    whitelisted = False
    for whitelist in global_visibility_whitelist:
      if target.startswith(whitelist):
        whitelisted = True

    if whitelisted:
      continue

    if len(attributes['visibility']) == 0:
      print('Empty visibility for target %s', target)
      return 1

    visibility = set(attributes['visibility'])
    visibility -= {'//*'}

    if len(visibility) == 0:
      # Proper visibility, limited to cobalt core repo
      continue

    if '*' in visibility:
      globally_visibile.append(target)
      continue

    unfound_visibility = set()
    while len(visibility) > 0:
      vis = visibility.pop()
      orig_vis = vis

      if vis.startswith('//'):
        vis = vis[2:]
        vis = vis.split(':')[0]
        vis = vis.split('*')[0]

      path = os.path.abspath(
          os.path.join(os.path.join(os.path.dirname(__file__), '..'), vis))
      if os.path.isfile(path) or os.path.isdir(path):
        continue

      unfound_visibility.add(orig_vis)

    for vis in unfound_visibility:
      out_of_tree_visibility.setdefault(vis, []).append(target)

  if len(globally_visibile) > 0:
    print('Found %d targets with global visibility:' % len(globally_visibile))
    for target in sorted(globally_visibile):
      print('  | %s' % target)

  for vis in sorted(out_of_tree_visibility.keys()):
    targets = out_of_tree_visibility[vis]
    print('Found %s targets with out-of-tree visibility `%s`' %
          (len(targets), vis))
    for target in sorted(targets):
      print('  | %s' % target)

  return 0


if __name__ == '__main__':
  exit(main())
