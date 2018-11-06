package config_writer

import "sort"

type Go struct {
	packageName string

	currentEnum       string
	currentEnumNames  map[uint32]string
	currentEnumValues map[string]uint32
}

func (_ *Go) getCommentPrefix() string { return "//" }

func (g *Go) writeExtraHeader(so *sourceOutputter) {
	so.writeLineFmt("package %s", toSnakeCase(g.packageName))
	so.writeLine("")
}

func (g *Go) writeEnumBegin(so *sourceOutputter, name ...string) {
	g.currentEnum = toPascalCase(name...)
	g.currentEnumNames = make(map[uint32]string)
	g.currentEnumValues = make(map[string]uint32)
	so.writeLineFmt("type %s int32", g.currentEnum)
	so.writeLine("")
	so.writeLine("const (")
}

func (g *Go) writeEnumEntry(so *sourceOutputter, value uint32, nameParts ...string) {
	name := toPascalCase(nameParts...)
	g.currentEnumNames[value] = name
	g.currentEnumValues[name] = value
	so.writeLineFmt("\t%s_%s %s = %d", g.currentEnum, name, g.currentEnum, value)
}

func (g *Go) writeEnumEnd(so *sourceOutputter) {
	so.writeLineFmt(")")

	var nameKeys []uint32
	for k := range g.currentEnumNames {
		nameKeys = append(nameKeys, k)
	}
	sort.Slice(nameKeys, func(i, j int) bool { return nameKeys[i] < nameKeys[j] })

	so.writeLineFmt("var %s_name = map[int32]string{", g.currentEnum)
	for _, key := range nameKeys {
		name := g.currentEnumNames[key]
		so.writeLineFmt("\t%d: \"%s\",", key, name)
	}
	so.writeLine("}")

	var valueKeys []string
	for k := range g.currentEnumValues {
		valueKeys = append(valueKeys, k)
	}
	sort.Strings(valueKeys)

	so.writeLineFmt("var %s_value = map[int32]string{", g.currentEnum)
	for _, key := range valueKeys {
		value := g.currentEnumValues[key]
		so.writeLineFmt("\t\"%s\": %d,", key, value)
	}
	so.writeLine("}")
}

func (_ *Go) writeEnumAlias(so *sourceOutputter, enumName, name []string) {}
func (_ *Go) writeNamespaceBegin(so *sourceOutputter, name ...string)     {}
func (_ *Go) writeNamespaceEnd(so *sourceOutputter)                       {}

func (_ *Go) writeConstInt(so *sourceOutputter, value uint32, name ...string) {
	so.writeLineFmt("const %s = %d", toPascalCase(name...), value)
}

func (_ *Go) writeStringConstant(so *sourceOutputter, value string, name ...string) {
	so.writeLineFmt("const %s = \"%s\"", toPascalCase(name...), value)
}

func GoOutputFactory(varName string, packageName string) OutputFormatter {
	return newSourceOutputter(&Go{packageName: packageName}, varName).getOutputFormatter()
}
