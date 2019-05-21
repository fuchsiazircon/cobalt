#!/usr/bin/env python

# Copyright 2019 The Fuchsia Authors. All rights reserved.
# Use of this source code is governed by a BSD-style license that can be
# found in the LICENSE file.

import os
import os.path
import subprocess

THIS_DIR = os.path.dirname(__file__)
SRC_ROOT_DIR = os.path.abspath(os.path.join(THIS_DIR, os.pardir))


# TODO(azani): Figure out a way to handle the case where the formatting tools
# are not present on the user's machine.
# TODO(azani): Add Python formatting.
# TODO(azani): Add cmake formatting.
def _fmt_cpp_file(abspath):
  "Format the c++ file at the specified absolute path."
  cmd = ["clang-format", "-i", "-style=google", abspath]
  print(" ".join(cmd))
  subprocess.check_call(cmd)


def _fmt_go_file(abspath):
  "Format the go path at the specified absolute path."
  cmd = ["gofmt", "-w", abspath]
  print(" ".join(cmd))
  subprocess.check_call(cmd)


def _fmt_gn_file(abspath):
  "Format the go path at the specified absolute path."
  cmd = ["gn", "format", "--in-place", abspath]
  print(" ".join(cmd))
  subprocess.check_call(cmd)


def _fmt_file(path):
  "Format the file at the path relative to SRC_ROOT_DIR."
  abspath = os.path.normpath(os.path.join(SRC_ROOT_DIR, path))
  _, ext = os.path.splitext(path)
  if ext in [".h", ".cc"]:
    _fmt_cpp_file(abspath)
    return True
  elif ext == ".go":
    _fmt_go_file(abspath)
  elif ext == ".gn":
    _fmt_gn_file(abspath)
    return True

  return False


def _git_status():
  "Get the files that are changed."
  status_str = subprocess.check_output(
      ["git", "status", "--ignored=no", "--porcelain"])
  return [l.split() for l in status_str.split("\n") if len(l.split()) >= 2]


def _git_show():
  "Get the files that changed in the last git commit."
  show_str = subprocess.check_output(
      ["git", "show", "--name-status", "--oneline"])
  lines = show_str.split("\n")
  return [l.split() for l in lines[1:] if len(l.split()) >= 2]


def _fmt_changed(changes):
  "Format the specified changed files. Leaves untracked files unchanged."
  files = set()
  formatted_count = 0
  skipped_count = 0
  for change in changes:
    op = change[0]
    filename = change[1]
    if filename in files:
      continue
    files.add(filename)
    if "R" in op:
      filename = change[-1]

    if "A" in op or "M" in op:
      if _fmt_file(filename):
        formatted_count += 1
      else:
        skipped_count += 1
  print("Fixed {} files and skipped {} files.".format(formatted_count,
                                                      skipped_count))


def fmt(also_fmt_last_commit):
  """If also_fmt_last_commit is False, format files with uncommitted changes.

   Otherwise, also format files changed in the latest commit.
  """
  changes = _git_status()
  if also_fmt_last_commit:
    changes += _git_show()
  _fmt_changed(changes)


if __name__ == "__main__":
  fmt(False)
