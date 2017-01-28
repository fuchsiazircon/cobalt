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

/*
Package implementing a simple gRPC server that performs unary RPC to
implement shuffler service whose definition can be found in
shuffler/shuffler.proto.

A shuffler listens to incoming requests from Encoders (end users),
strips the user metadata like IP-address, timestamps etc before buffering
them locally based on the metadata information provided in the request.
*/

package receiver

import (
	"fmt"
	"net"

	"github.com/golang/glog"
	"github.com/golang/protobuf/proto"
	"github.com/golang/protobuf/ptypes/empty"
	"golang.org/x/net/context"
	"google.golang.org/grpc"
	"google.golang.org/grpc/codes"
	"google.golang.org/grpc/credentials"

	shufflerpb "cobalt"
	"storage"
	util "util"
)

var (
	store storage.Store
)

// ShufflerServer implements the Shufffler service.
type ShufflerServer struct{}

// Collector serves incoming encoder requests.
type Collector interface {
	startServer()
}

// GrpcServer specifies the configuration options for setting up a Grpc server.
type GrpcServer struct {
	// Connection uses TLS if true, else plain TCP
	EnableTLS bool
	// The TLS cert file
	CertFile string
	// The TLS key file
	KeyFile string
	// The server port
	Port int
	// Starts the server immediately if true
	Start bool
}

// decryptEnvelope decrypts the incoming encoder message and returns the sealed
// envelope or an error.
func decryptEnvelope(encryptedMessage *shufflerpb.EncryptedMessage) (*shufflerpb.Envelope, error) {
	// TODO(ukode): Add impl for decrypting the sealed envelope.
	pubKey := encryptedMessage.PubKey
	ciphertext := encryptedMessage.Ciphertext

	c := util.NoOpCrypter{}

	envelope := &shufflerpb.Envelope{}
	err := proto.Unmarshal(c.Decrypt(ciphertext, pubKey), envelope)
	return envelope, err
}

// Process processes the incoming encoder requests and persists them locally in
// a random order. During dispatching, the records get sent to Analyzer and
// deleted from Shuffler.
func (s *ShufflerServer) Process(ctx context.Context,
	encryptedMessage *shufflerpb.EncryptedMessage) (*empty.Empty, error) {
	glog.V(2).Infoln("Process() is invoked.")
	envelope, err := decryptEnvelope(encryptedMessage)

	if err != nil {
		return nil, grpc.Errorf(codes.InvalidArgument, "Failed to decrypt encrypted message: %v", err)
	}

	// TODO(ukode): Some notes here for future development:
	// Check the recipient first. If the request is intended for another Shuffler
	// do not open the envelope and route it to the next Shuffler directly using
	// a forwarder thread. Forward the request to the next Shuffler in chain for
	// further processing. This will be implemented by queueing the request in
	// a channel that the forwarder can consume and dispatch to the next
	// Shuffler |envelope.RecipientUrl|.
	if err := store.AddAllObservations(envelope.GetBatch()); err != nil {
		return nil, err
	}
	/*
		for _, batch := range envelope.GetBatch() {
			if batch != nil {
				for _, encryptedObservation := range batch.GetEncryptedObservation() {
					if encryptedObservation == nil {
						return nil, grpc.Errorf(codes.InvalidArgument, "One of the encrypted_observations in one of the ObservationBatches with metadata [%v] was null", batch.GetMetaData())
					}

					// Extract the Observation from the sealed envelope, save it in Shuffler
					// data store for dispatcher to consume and forward to Analyzer based on
					// some dispatch criteria. The data store shuffles the order of the
					// Observation before persisting.
					om := batch.GetMetaData()
					if om == nil {
						return nil, grpc.Errorf(codes.InvalidArgument, "One of the observation's MetaData field is not set.")
					}

					dbVal := storage.NewObservationVal(encryptedObservation)
					if err := store.AddObservation(om, dbVal); err != nil {
						glog.V(2).Infoln("AddObservation failed with error:", err)
						return nil, grpc.Errorf(codes.Internal, "Internal error in processing one of the observations with metadata: %v", om)
					}
				}
			} else {
				glog.V(2).Infoln("One of the Observationbatches is not set.")
			}
		}*/
	glog.V(2).Infoln("Process() done, returning OK.")
	return &empty.Empty{}, nil
}

// Run serves incoming encoder requests and blocks forever unless a fatal error
// occurs in the network layer. Run is invoked by the receiver goroutine in
// shuffler_main and can result in a fatal error if invoked twice within the
// same process.
func Run(dataStore storage.Store, collector Collector) {
	if dataStore == nil {
		glog.Fatal("Invalid data store handle, exiting.")
	}

	if store != nil {
		glog.Fatal("Run() cannot be invoked twice, exiting.")
	}

	// Initialize global store handle
	store = dataStore

	collector.startServer()
}

// startServer sets up and starts the grpc server using configuration from
// |GrpcServer|.
func (s *GrpcServer) startServer() {
	if !s.Start {
		glog.Info("Grpc: Shuffler service not started as |start| option is disabled.")
		return
	}
	lis, err := net.Listen("tcp", fmt.Sprintf(":%d", s.Port))
	if err != nil {
		glog.V(2).Info("Grpc: Error in accepting connections on port [", s.Port, "]:", err)
		return
	}
	var opts []grpc.ServerOption
	if s.EnableTLS {
		creds, err := credentials.NewServerTLSFromFile(s.CertFile, s.KeyFile)
		if err != nil {
			glog.V(2).Info("Grpc: Failed to generate credentials:", err)
			return
		}
		opts = []grpc.ServerOption{grpc.Creds(creds)}
	}

	glog.V(2).Info("Starting Shuffler on port [", s.Port, "]...")
	grpcServer := grpc.NewServer(opts...)
	shufflerpb.RegisterShufflerServer(grpcServer, new(ShufflerServer))
	grpcServer.Serve(lis)
}
