// Copyright 2017 The Fuchsia Authors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//    http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

/*
This file contains a program that runs and prints Cobalt reports.
The program may be used in two modes, specified by the boolean flag -interactive.

In interactive mode the program runs an interactive command loop that
allows an operator to run multiple reports, specifying the ReportConfig id
for each report.

In non-interactive mode the program runs a single report using the
ReportConfig id specified by the flag -report_config_id.

In both cases the customer and project IDs are specified via the flags
-customer_id and -project_id and the output of the report is written to
CSV format to the console, or to the file specified by the flag -csv_file.
*/

package main

import (
  "bytes"
  "compress/gzip"
  "config"
  "fmt"
  "io/ioutil"
  descriptor "github.com/golang/protobuf/protoc-gen-go/descriptor"
  proto "github.com/golang/protobuf/proto"
)

type describable interface {
  Descriptor() ([]byte, []int)
}

func getFileDescriptor(d describable) (desc descriptor.FileDescriptorProto, err error) {
  err = nil
  descBytesCompressed, _ := d.Descriptor()
  var gr *gzip.Reader

  gr, err = gzip.NewReader(bytes.NewReader(descBytesCompressed))
  if err != nil {
    return
  }

  var descBytes []byte
  descBytes, err = ioutil.ReadAll(gr)
  if err != nil {
    return
  }

  if err = proto.Unmarshal(descBytes, &desc); err != nil {
    return
  }

  return
}


func main() {
  c := config.Config{}
  desc, err := getFileDescriptor(&c)
  if err != nil {
    panic(err)
  }

  fmt.Println(*desc.Name)
  fmt.Println(*desc.Package)
  for _, mt := range desc.MessageType {
    fmt.Println(*mt.Name)
  }
}
