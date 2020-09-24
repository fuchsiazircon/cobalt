#!/usr/bin/env python3

# Copyright 2020 The Fuchsia Authors. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.

import tempfile
import xml.etree.ElementTree as ElementTree
import subprocess
import os

THIS_DIR = os.path.abspath(os.path.dirname(__file__))
ROOT_DIR = os.path.abspath(os.path.join(THIS_DIR, '..'))


def update_from_manifest(manifest_path):
  print('Parsing %s' % manifest_path)
  flower_tree = ElementTree.parse(manifest_path)
  root = flower_tree.getroot()

  print('Checking through projects...')
  for item in root.findall('./projects/project'):
    full_path = os.path.join(ROOT_DIR, item.attrib['path'])
    if os.path.isdir(full_path):
      savedDir = os.getcwd()
      try:
        os.chdir(full_path)
        root_dir = subprocess.check_output(
            ['git', 'rev-parse', '--show-toplevel']).decode('utf-8').strip()
        if root_dir != full_path:
          continue

        current_hash = subprocess.check_output(['git', 'rev-parse', 'HEAD'
                                               ]).decode('utf-8').strip()
        if current_hash != item.attrib['revision']:
          print('Updating %s to %s' %
                (item.attrib['path'], item.attrib['revision']))
          subprocess.check_call(['git', 'fetch', 'origin'])
          subprocess.check_call(['git', 'checkout', item.attrib['revision']])
      finally:
        os.chdir(savedDir)


def update_submodules(integration_repo, manifest_files):
  with tempfile.TemporaryDirectory(
      prefix='fuchsia-integration-') as integration_dir:
    print('Checking out integration repo...')
    subprocess.check_call(['git', 'clone', integration_repo, integration_dir])
    print()

    for manifest_file in manifest_files:
      update_from_manifest(os.path.join(integration_dir, manifest_file))


if __name__ == '__main__':
  update_submodules('http://fuchsia.googlesource.com/integration',
                    ['third_party/flower'])
