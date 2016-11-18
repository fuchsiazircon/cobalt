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

#ifndef COBALT_ENCODER_ENCODER_H_
#define COBALT_ENCODER_ENCODER_H_

#include <memory>
#include <string>
#include <vector>

#include "./encrypted_message.pb.h"
#include "./observation.pb.h"
#include "config/config.h"
#include "encoder/client_secret.h"
#include "encoder/date_policy.h"
#include "encoder/shuffler.pb.h"

namespace cobalt {
namespace encoder {

// An Encoder is used for encoding raw values into Observations. An Observation
// is the unit of encoded data that is sent from a client to the Shuffler and
// ultimately to the Analyzer.
//
// An instance of Encoder is associated with a single customer project. Once
// constructed the instance may be used repeatedly to encode many different
// values for many different metrics in that project.
//
// Encoder offers a simple and an advanced API. The simple API may be used for
// metrics that have only a single part. The advanced API must be used for
// metrics that have multiple parts.
//
// The raw values that are inputs to an encoding are typed. We currently handle
// three different types:
// (a) UTF8, human-readable strings
// (b) Integers
// (c) Uninterpretted blobs of bytes
//
// Each call to any of the Encode*() methods specifies a metric and (implicitly
// or explicitly) a metric part name. Each metric part has a type and the type
// of the value passed to Encode*() must correspond to the type of the metric
// part.
//
// Each call to any of the Encode*() methods also specifies an encoding config.
// Not every data type is compatible with every encoding type. Currently the
// following combinatations are supported:
// (a) UTF8, human-readable strings are compatible with all encoding types.
// (b) Integers are compatible with Basic RAPPOR only.
// (c) Blobs are compatible with Forculus only.
class Encoder {
 public:
  // Constructs an Encoder with the following data:
  //
  // customer_id, project_id: Specifies a customer's project. All Observations
  //     produced by the constructed Encoder will be for this project. All
  //     metric_id's and encoding_config_id's passed to the Encode*() methods
  //     are interpretted relative to this project.
  //
  // client_config: Static config describing the state of the Cobalt system.
  //
  // client_secret: A random secret that is generated once on the client
  //                and then persisted on the client.
  Encoder(uint32_t customer_id, uint32_t project_id,
          const EncoderClientConfig& client_config,
          ClientSecret client_secret);

  enum Status {
    kOK = 0,

    // Returned by the Encode*() methods in the simple API if the specified
    // metric has more than one part.
    kFailedPrecondition,

    // Returned by the Encode*() methods if an invalid ID or metric part name
    // is specified or if the data type of a value does not correspond to
    // the data type of the MetricPart or is not consistent with the
    // specified encoding. See comments at the top of this file for details.
    kInvalidArguments,

    // Returned by the Encode*() methods if the arguments passed to the
    // constructor are invalid.
    kInvalidConfig,

    // Returned by the Encode*() methods if the encoding operation failed for
    // any reason.
    kEncodingFailed
  };

  /////////////////////////////////////////////////////////////////////////////
  //                            The simple API
  //
  // This API may be used to generate encoded observations for a metric that
  // has only a single part. In this case it is not necessary to specify a
  // metric part name and it is only necessary to give a single typed value to
  // be encoded.
  ////////////////////////////////////////////////////////////////////////////

  // Encodes the utf8, human-readable string |value| using the specified
  // encoding for the specified metric. Populates |out| with the encoded
  // observation. Returns kOK on success or an error Status on failure.
  Status EncodeString(uint32_t metric_id, uint32_t encoding_config_id,
                      const std::string& value, Observation* out);

  // Encodes the integer |value| using the specified encoding for the specified
  // metric. Returns kOK on success or an error Status on failure.
  Status EncodeInt(uint32_t metric_id, uint32_t encoding_config_id,
                   int64_t value, Observation* out);

  // Encodes |num_bytes| of uninterpreted data from |data| using the specified
  // encoding for the specified metric. Returns kOK on success or an error
  // Status on failure.
  Status EncodeBlob(uint32_t metric_id, uint32_t encoding_config_id,
                    void* data, size_t num_bytes, Observation* out);


  /////////////////////////////////////////////////////////////////////////////
  //                            The advanced API
  //
  // This API must be used to generate encoded observations for a metric that
  // has more than one metric part. In this case a Value has multiple typed
  // parts and each part must specify both a metric part name and an encoding
  // config that it is associated with.
  ////////////////////////////////////////////////////////////////////////////

  // Encodes the multi-part |value| for the specified metric. Returns kOK on
  // success or an error Status on failure.
  Status Encode(uint32_t metric_id, const Value& value, Observation* out);

  // A multi-part value of a metric to be encoded into a mult-part Observation.
  // This is the input to Encoder::Encode(). Construct an instance of Value and
  // then repeatedly invoke the Add*() methods to add parts to the value.
  // Finally pass the value to the Encoder::Encode() method.
  class Value {
    // Adds the utf8, human-readable string |value| to this multi-part Value,
    // associates it with the metric part named |part_name| and requests that it
    // be encoded using the configuration specified by |encoding_config_id|.
    void AddStringPart(uint32_t encoding_config_id,
        const std::string& part_name, const std::string& value);

    // Adds the integer |value| to this multi-part Value, associates
    // it with the metric part named |part_name| and requests that it be
    // encoded using the configuration specified by |encoding_config_id|.
    void AddIntPart(uint32_t encoding_config_id,
        const std::string& part_name, int64_t value);

    // Adds |num_bytes| of uninterpreted data from |data| to this Value,
    // associates it with the metric part named |part_name| and requests that
    // it be encoded using the configuration specified by |encoding_config_id|.
    void AddBlobPart(uint32_t encoding_config_id,
        const std::string& part_name, void* data, size_t num_bytes);

   private:
    std::vector<ValuePartData> value_parts_;
  }
};

}  // namespace encoder
}  // namespace cobalt

#endif  // COBALT_ENCODER_ENCODER_H_
