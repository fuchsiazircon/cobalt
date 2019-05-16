package source_generator

import (
  "fmt"
  "io"
  "strings"
)

// Write a depfile listing the files in 'files' at the location specified by
// outFile.
func writeDepFile(formats, inputFiles []string, generateFilename func(string) string, w io.Writer) error {
	// Since all targets share the same dependencies, we only need to output one.
	// TODO(azani): Generate one line per output file since different builds might need different generated files.
	if len(formats) == 0 {
		return nil
	}
	_, err := io.WriteString(w, fmt.Sprintf("%s: %s\n", generateFilename(formats[0]), strings.Join(inputFiles, " ")))

	return err
}
