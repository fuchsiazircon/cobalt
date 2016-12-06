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
	"flag"
	"os"
	"path/filepath"

	"github.com/golang/glog"

	shufflerpb "cobalt"
	"config"
	"dispatcher"
	"receiver"
	"storage"
)

var (
	tls        = flag.Bool("tls", false, "Connection uses TLS if true, else plain TCP")
	certFile   = flag.String("cert_file", "", "The TLS cert file")
	keyFile    = flag.String("key_file", "", "The TLS key file")
	port       = flag.Int("port", 50051, "The server port")
	configFile = flag.String("config_file", "", "The Shuffler config file")
)

func main() {
	flag.Parse()

	// Initialize and load Shuffler configuration
	if configFile == nil {
		pwd, err := os.Getwd()
		if err != nil {
			glog.Error("Error loading shuffler config: %v", err)
		}
		// Use static config file
		configFileName := filepath.Join(pwd, "shuffler/src/config", "config_v0.txt")
		configFile = &configFileName
	}

	config, err := config.LoadConfig(*configFile)
	if err != nil {
		glog.Error("Error loading shuffler config: %v", err)
	}

	// Initialize in-memory Shuffler data store
	var store storage.Store
	store = storage.NewMemStore()

	// Start dispatcher
	ch := make(chan *shufflerpb.Envelope)
	go dispatcher.Dispatch(ch, config, store)

	// Start listening on receiver
	if glog.V(2) {
		glog.Info("Listening for incoming encoder requests on port [", *port, "]...")
	}
	receiver.ReceiveAndStore(*tls, *certFile, *keyFile, *port, ch)
}
