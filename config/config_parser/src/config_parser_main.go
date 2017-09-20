// Copyright 2016 The Fuchsia Authors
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

package main

import (
  "fmt"
  
  "encoding/json"
  "config"
  jsonpb "github.com/golang/protobuf/jsonpb"
  yaml "github.com/go-yaml/yaml"
)

func toJsonCompatibleValue(i interface{}) interface{} {
  switch t := i.(type) {
  case map[interface{}]interface{}:
    return toStrMap(t)
  case []byte:
    return t
  case []interface{}:
    var arr []interface{}
    for _, v := range t {
      arr = append(arr, toJsonCompatibleValue(v))
      return arr
    }
  }
  return i
}

func toStrMap(i map[interface{}]interface{}) (o map[string]interface{}) {
  o = make(map[string]interface{})
  for k, v := range i {
    s, ok := k.(string)
    if !ok {
      panic("Not a string!!!!!")
    }
    o[s] = toJsonCompatibleValue(v)
  }
  return o
}


func tryYaml() {
  s := `
encoding_configs:
  - forculus:
      threshold: 10000
metric_configs:
  - customer_id: 10
    id: 12
  `
  m := map[interface{}]interface{}{}
  yaml.Unmarshal([]byte(s), &m)
  fmt.Println(m)

  b, err := json.MarshalIndent(toStrMap(m), "", "  ")
  if err != nil {
    panic(err)
  }
  fmt.Println(string(b))

  fmt.Println(m)

  c := config.Config{}
  if err := jsonpb.UnmarshalString(string(b), &c); err != nil {
    panic(err)
  }
  fmt.Printf("%v\n", c)
}

func main() {
  tryYaml()
  /*
  s := `{
    "encoding_configs": [
      {
        "forculus": {
          "threshold": 10000
        }
      }
    ],
    "metric_configs": [
      {
        "customer_id": 10,
        "id": 12
      }
    ]
  }
  `
  c := config.Config{}
  if err := jsonpb.UnmarshalString(s, &c); err != nil {
    panic(err)
  }
  fmt.Printf("%v\n", c)

  e := config.EncodingConfig{
    Config: &config.EncodingConfig_BasicRappor{
      &config.BasicRapporConfig{
        Prob_0Becomes_1: 0.5,
      },
    },
  }
  m := jsonpb.Marshaler{}
  j, err := m.MarshalToString(&e)
  if err != nil {
    panic(err)
  }
  fmt.Println(j)
  */
}
