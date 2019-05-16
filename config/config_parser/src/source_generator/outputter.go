package source_generator

import (
	"config"
	"flag"
	"fmt"
	"io"
	"os"
	"path/filepath"
	"strings"
)

var (
	addFileSuffix = flag.Bool("add_file_suffix", false, "Append the out_format to the out_file, even if there is only one out_format specified")
	outFile       = flag.String("output_file", "", "File to which the serialized config should be written. Defaults to stdout. When multiple output formats are specified, it will append the format to the filename")
	outFilename   = flag.String("out_filename", "", "The base name to use for writing files. Should not be used with output_file.")
	outDir        = flag.String("out_dir", "", "The directory into which files should be written.")
	outFormat     = flag.String("out_format", "bin", "Specifies the output formats (separated by ' '). Supports 'bin' (serialized proto), 'b64' (serialized proto to base 64), 'cpp' (a C++ file containing a variable with a base64-encoded serialized proto.) 'dart' (a Dart library), and 'rust' (a rust crate)")
	forTesting    = flag.Bool("for_testing", false, "Generates a constant for each report ID. Report names should be unique in the registry.")
	namespace     = flag.String("namespace", "", "When using the 'cpp' or 'rust' output format, this will specify the period-separated namespace within which the config variable must be placed.")
	dartOutDir    = flag.String("dart_out_dir", "", "The directory to write dart files to (if different from out_dir)")
	varName       = flag.String("var_name", "config", "When using the 'cpp' or 'dart' output format, this will specify the variable name to be used in the output.")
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

func generateFilename(format string) string {
	return getFilenameGenerator(*outFile, *outFilename, *outDir, *dartOutDir)(format)
}

// Write a depfile listing the files in 'files' at the location specified by
// outFile.
func writeDepFile(formats, files []string, depFile string) error {
	w, err := os.Create(depFile)
	if err != nil {
		return err
	}
	defer w.Close()

	// Since all targets share the same dependencies, we only need to output one.
	if len(formats) > 0 {
		_, err = io.WriteString(w, fmt.Sprintf("%s: %s\n", generateFilename(formats[0]), strings.Join(files, " ")))
	}

	return err
}

// TODO(azani): Switch to comma-separated.
func parseOutFormatList(outFormat string) []string {
	return strings.FieldsFunc(outFormat, func(c rune) bool { return c == ' ' })
}

func WriteDepFileFromFlags(files []string, depFile string) error {
	if *outFile == "" && *outFilename == "" {
		return fmt.Errorf("-dep_file requires -output_file or -out_filename")
	}
	return writeDepFile(parseOutFormatList(*outFormat), files, depFile)
}

func checkFlags() error {
	if *outFile != "" && *outFilename != "" {
		return fmt.Errorf("-output_file and -out_filename are mutually exclusive.")
	}

	if (*outDir != "" || *dartOutDir != "") && *outFile != "" {
		return fmt.Errorf("-output_file should not be set at the same time as -out_dir or -dart_out_dir")
	}

	if (*outDir != "" || *dartOutDir != "") && *outFilename == "" {
		return fmt.Errorf("-out_dir or -dart_out_dir require specifying -out_filename.")
	}
	return nil
}

func getOutputFormatter(format, namespace, varName string, forTesting bool) (OutputFormatter, error) {
	namespaceList := []string{}
	if namespace != "" {
		namespaceList = strings.Split(namespace, ".")
	}
	switch format {
	case "bin":
		return BinaryOutput, nil
	case "b64":
		return Base64Output, nil
	case "cpp":
		return CppOutputFactory(varName, namespaceList, forTesting), nil
	case "dart":
		return DartOutputFactory(varName, forTesting), nil
	case "rust":
		return RustOutputFactory(varName, namespaceList, forTesting), nil
	default:
		return nil, fmt.Errorf("'%v' is an invalid out_format parameter. 'bin', 'b64', 'cpp', 'dart', and 'rust' are the only valid values for out_format.", format)
	}
}

func WriteConfigFromFlags(c, filtered *config.CobaltRegistry) error {
	checkFlags()
	for _, format := range parseOutFormatList(*outFormat) {
		outputFormatter, err := getOutputFormatter(format, *namespace, *varName, *forTesting)
		if err != nil {
			return err
		}

		// Then, we serialize the configuration.
		configBytes, err := outputFormatter(c, filtered)
		if err != nil {
			return err
		}

		// Check that the output file is not empty.
		if len(configBytes) == 0 {
			return fmt.Errorf("Output file is empty.")
		}

		/*
			// If no errors have occured yet and checkOnly was set, we are done.
			if *checkOnly {
				fmt.Printf("%s OK\n", config_parser.GetConfigLocationFromFlags())
				os.Exit(0)
			}
		*/

		// By default we print the output to stdout.
		w := os.Stdout

		if *outFile != "" || *outFilename != "" {
			fname := generateFilename(format)
			w, err = os.Create(fname)
			if err != nil {
				return err
			}
		}

		if _, err := w.Write(configBytes); err != nil {
			return err
		}
	}
	return nil
}
