package config_parser

import "testing"

func TestIdFromName(t *testing.T) {
	id := idFromName("test_name")
	expected := uint64(0x66bc2d369529900d)
	if id != expected {
		t.Errorf("%x != %x", id, expected)
	}
}
