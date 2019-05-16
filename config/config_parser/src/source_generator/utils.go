package source_generator

import (
  "fmt"
  "strings"
  "path/filepath"
)

func getFilenameGenerator(outFile, outFilename, outDir, dartOutDir string) func(string) string {
	if outFilename == "" {
		return func(_ string) string { return outFile }
	}

	return func(format string) string {
		dir := outDir
		if format == "dart" && dartOutDir != "" {
			dir = dartOutDir
		}
		fnameBase := filepath.Join(dir, outFilename)
		switch format {
		case "bin":
			return fmt.Sprintf("%s.pb", fnameBase)
		case "cpp":
			return fmt.Sprintf("%s.cb.h", fnameBase)
		case "rust":
			return fmt.Sprintf("%s.rs", fnameBase)
		default:
			return fmt.Sprintf("%s.%s", fnameBase, format)
		}
	}
}

// TODO(azani): Switch to comma-separated.
func parseOutFormatList(outFormat string) []string {
	return strings.FieldsFunc(outFormat, func(c rune) bool { return c == ' ' })
}
