#!/usr/bin/env python
# Copyright 2019 The Fuchsia Authors
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#    http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.

"""Tests basic functionality of the cobaltb.py tool.

BLURB BLURB BLURB
"""

import os
import sys

THIS_DIR = os.path.dirname(__file__)
MOCK_DIR = os.path.abspath(os.path.join(THIS_DIR, 'third_party', 'python', 'mock'))
sys.path.insert(0, MOCK_DIR)

#from third_party.python.mock import patch
from mock import patch
import unittest

import cobaltb

class ArgumentParsingTest(unittest.TestCase):
  def testLint(self):
    # Test that with no arguments, both 'go' and 'cpp' flags gets set to true.
    _, args = cobaltb.parse_args(['lint'])
    self.assertEqual(args.go, True)
    self.assertEqual(args.cpp, True)

    # Test '--go' and '--cpp' flags can be individually set.
    _, args = cobaltb.parse_args(['lint', '--go'])
    self.assertEqual(args.go, True)
    self.assertEqual(args.cpp, False)
    _, args = cobaltb.parse_args(['lint', '--cpp'])
    self.assertEqual(args.go, False)
    self.assertEqual(args.cpp, True)

    # Test that setting both '--go' and '--cpp' raises an error and exits.
    with self.assertRaises(SystemExit):
      cobaltb.parse_args(['lint', '--cpp', '--go'])


class CommandTest(unittest.TestCase):
  def setUp(selfself):
    pass

  def testLint(self):
    with patch.object(cobaltb, 'run_cpplint') as cpplint_mock, \
        patch.object(cobaltb, 'run_golint') as golint_mock, \
        self.assertRaises(SystemExit):
      _, args = cobaltb.parse_args(['lint'])
      cobaltb.lint(args)
    cpplint_mock.assert_called_once()
    golint_mock.assert_called_once()

    with patch.object(cobaltb, 'run_cpplint') as cpplint_mock, \
        patch.object(cobaltb, 'run_golint') as golint_mock, \
        self.assertRaises(SystemExit):
      _, args = cobaltb.parse_args(['lint', '--cpp'])
      cobaltb.lint(args)
    cpplint_mock.assert_called_once()
    golint_mock.assert_not_called()

    with patch.object(cobaltb, 'run_cpplint') as cpplint_mock, \
        patch.object(cobaltb, 'run_golint') as golint_mock, \
        self.assertRaises(SystemExit):
      _, args = cobaltb.parse_args(['lint', '--go'])
      cobaltb.lint(args)
    cpplint_mock.assert_not_called()
    golint_mock.assert_called_once()


if __name__ == "__main__":
  unittest.main()
