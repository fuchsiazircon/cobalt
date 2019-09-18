// Copyright 2019 The Fuchsia Authors. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

// This file implements outputLanguage for Go
package source_generator

type Go struct{}

func (_ Go) getCommentPrefix() string { return "//" }

func (_ Go) writeExtraHeader(so *sourceOutputter) {
	so.writeLine("package netstack_metrics")
}

func (_ Go) writeEnumBegin(so *sourceOutputter, name ...string) {
	so.writeLineFmt("type %s uint32", toPascalCase(name...))
	so.writeLine("const (")
	so.writeLineFmt("_ %s = iota", toPascalCase(name...))
}

func (_ Go) writeEnumEntry(so *sourceOutputter, value uint32, name ...string) {
	so.writeLineFmt("  %s = %d,", toPascalCase(name...), value)
}

func (_ Go) writeEnumAliasesBegin(so *sourceOutputter, name ...string) {}

func (_ Go) writeEnumAlias(so *sourceOutputter, name, from, to []string) {}

func (_ Go) writeEnumEnd(so *sourceOutputter, name ...string) {
	so.writeLineFmt(")")
}

func (_ Go) writeEnumExport(so *sourceOutputter, enumName, name []string) {}

func (_ Go) writeNamespaceBegin(so *sourceOutputter, name ...string) {
	so.writeLineFmt("package %s", toSnakeCase(name...))
}

func (_ Go) writeNamespaceEnd(so *sourceOutputter) {}

func (_ Go) writeConstInt(so *sourceOutputter, value uint32, name ...string) {
	so.writeLineFmt("const %s u32 = %d;", toPascalCase(name...), value)
}

func (_ Go) writeStringConstant(so *sourceOutputter, value string, name ...string) {
	so.writeLineFmt("const %s string = \"%s\";", toPascalCase(name...), value)
}

// varName will be the name of the variable containing the base64-encoded serialized proto.
// namespace is a list of nested namespaces inside of which the variable will be defined.
// If forTesting is true, a constant will be generated for each report ID, based on the report's name.
func GoOutputFactory(varName string, namespace []string, forTesting bool) OutputFormatter {
	return newSourceOutputterWithNamespaces(Go{}, varName, namespace, forTesting).getOutputFormatter()
}
