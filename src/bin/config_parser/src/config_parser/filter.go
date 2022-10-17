package config_parser

import (
	"config"
	"fmt"
	"strconv"
	"strings"

	"google.golang.org/protobuf/proto"
	"google.golang.org/protobuf/reflect/protoreflect"
	"google.golang.org/protobuf/types/descriptorpb"
)

// FilterHideOnClient recursively traverses the argument and unsets the values
// of fields which are annotated with `(cobalt_options).hide_on_client = true`.
func FilterHideOnClient(c *config.CobaltRegistry) {
	redact(c.ProtoReflect())
}

// Adapted from https://blog.golang.org/protobuf-apiv2.
func redact(m protoreflect.Message) {
	m.Range(func(fd protoreflect.FieldDescriptor, v protoreflect.Value) bool {
		if options, ok := fd.Options().(*descriptorpb.FieldOptions); ok {
			if options, ok := proto.GetExtension(options, config.E_CobaltOptions).(*config.CobaltOptions); ok {
				if options != nil && options.HideOnClient {
					m.Clear(fd)
				}
			}
		}

		switch fd.Kind() {
		case protoreflect.MessageKind, protoreflect.GroupKind:
			if !fd.IsList() && !fd.IsMap() {
				redact(v.Message())
			}
		}

		return true
	})
}

// parseCustomerAndProject parses a customer ID and project ID from a exclude_project string.
func parseCustomerAndProject(excludeProject string) (uint32, uint32, error) {
	excludeProjectStrings := strings.Split(excludeProject, ":")
	if len(excludeProjectStrings) > 2 {
		return 0, 0, fmt.Errorf("exclude_project value must be in the form 'customer_id:project_id': %v", excludeProject)
	}
	if len(excludeProjectStrings) < 2 {
		return 0, 0, fmt.Errorf("exclude_project value must be in the form 'customer_id:project_id': %v", excludeProject)
	}
	customerId, err := strconv.ParseUint(excludeProjectStrings[0], 10, 32)
	if err != nil {
		return 0, 0, err
	}
	projectId, err := strconv.ParseUint(excludeProjectStrings[1], 10, 32)
	if err != nil {
		return 0, 0, err
	}
	return uint32(customerId), uint32(projectId), nil
}

// RemoveExcludedProjects removes filtered projects from the configs.
func RemoveExcludedProjects(excludeProjects []string, configs []ProjectConfigData) ([]ProjectConfigData, error) {
	// Build a map of customer IDs to a set of the project IDs to filter.
	customersToFilter := make(map[uint32]map[uint32]bool)
	for _, excludeProject := range excludeProjects {
		customerId, projectId, err := parseCustomerAndProject(excludeProject)
		if err != nil {
			return nil, err
		}
		customer, ok := customersToFilter[customerId]
		if !ok {
			customersToFilter[customerId] = make(map[uint32]bool)
			customer = customersToFilter[customerId]
		}
		customer[projectId] = true
	}
	filteredConfigs := configs[:0]
	for _, config := range configs {
		if customer, ok := customersToFilter[config.CustomerId]; ok {
			if _, ok = customer[config.ProjectId]; ok {
				continue
			}
		}
		filteredConfigs = append(filteredConfigs, config)
	}
	return filteredConfigs, nil
}
