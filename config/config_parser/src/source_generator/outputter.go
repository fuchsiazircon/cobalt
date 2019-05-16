package source_generator

import (
  "config"
  "flag"
  "fmt"
  "strings"
  "os"
	"io"
	"io/ioutil"
)

var (
	addFileSuffix  = flag.Bool("add_file_suffix", false, "Append the out_format to the out_file, even if there is only one out_format specified")
	outFile        = flag.String("output_file", "", "File to which the serialized config should be written. Defaults to stdout. When multiple output formats are specified, it will append the format to the filename")
	outFilename    = flag.String("out_filename", "", "The base name to use for writing files. Should not be used with output_file.")
	outDir         = flag.String("out_dir", "", "The directory into which files should be written.")
	outFormat      = flag.String("out_format", "bin", "Specifies the output formats (separated by ' '). Supports 'bin' (serialized proto), 'b64' (serialized proto to base 64), 'cpp' (a C++ file containing a variable with a base64-encoded serialized proto.) 'dart' (a Dart library), and 'rust' (a rust crate)")
	forTesting     = flag.Bool("for_testing", false, "Generates a constant for each report ID. Report names should be unique in the registry.")
	namespace      = flag.String("namespace", "", "When using the 'cpp' or 'rust' output format, this will specify the period-separated namespace within which the config variable must be placed.")
	dartOutDir     = flag.String("dart_out_dir", "", "The directory to write dart files to (if different from out_dir)")
	varName        = flag.String("var_name", "config", "When using the 'cpp' or 'dart' output format, this will specify the variable name to be used in the output.")
)

func generateFilename(format string) string {
	if *outFilename != "" {
		dir := *outDir
		if format == "dart" && *dartOutDir != "" {
			dir = *dartOutDir
		}
		fnameBase := fmt.Sprintf("%s/%s", dir, *outFilename)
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
	} else {
		return *outFile
	}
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

func WriteDepFileFromFlags(files []string, depFile string) error {
	if *outFile == "" && *outFilename == "" {
		return fmt.Errorf("-dep_file requires -output_file or -out_filename")
	}
	outFormats := strings.FieldsFunc(*outFormat, func(c rune) bool { return c == ' ' })
  return writeDepFile(outFormats, files, depFile)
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

func WriteConfigFromFlags(c, filtered *config.CobaltRegistry) error {
	outFormats := strings.FieldsFunc(*outFormat, func(c rune) bool { return c == ' ' })
	for _, format := range outFormats {
		var outputFormatter OutputFormatter
		switch format {
		case "bin":
			outputFormatter = BinaryOutput
		case "b64":
			outputFormatter = Base64Output
		case "cpp":
			namespaceList := []string{}
			if *namespace != "" {
				namespaceList = strings.Split(*namespace, ".")
			}
			outputFormatter = CppOutputFactory(*varName, namespaceList, *forTesting)
		case "dart":
			outputFormatter = DartOutputFactory(*varName, *forTesting)
		case "rust":
			namespaceList := []string{}
			if *namespace != "" {
				namespaceList = strings.Split(*namespace, ".")
			}
			outputFormatter = RustOutputFactory(*varName, namespaceList, *forTesting)
		default:
			return fmt.Errorf("'%v' is an invalid out_format parameter. 'bin', 'b64', 'cpp', 'dart', and 'rust' are the only valid values for out_format.", *outFormat)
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

		// If an output file is specified, we write to a temporary file and then rename
		// the temporary file with the specified output file name.
		if *outFile != "" || *outFilename != "" {
			if w, err = ioutil.TempFile("", "cobalt_config"); err != nil {
				return err
			}
			defer w.Close()
		}

		_, err = w.Write(configBytes)
		if err != nil {
			return err
		}

		fname := generateFilename(format)

		if fname != "" {
			if err := os.Rename(w.Name(), fname); err != nil {
				// Rename doesn't work if /tmp is in a different partition. Attempting to copy.
				// TODO(azani): Look into doing this atomically.
				in, err := os.Open(w.Name())
				if err != nil {
					return err
				}
				defer in.Close()

				out, err := os.Create(fname)
				if err != nil {
					return err
				}
				defer out.Close()

				_, err = io.Copy(out, in)
				if err != nil {
					return err
				}
			}
		}
	}
  return nil
}
