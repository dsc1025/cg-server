package resource

import (
	"errors"
	"gopkg.in/yaml.v3"
	"slices"
	"strings"
	"testing"
)

func TestMapping(t *testing.T) {
	failed := errors.New("allocation failed")
	build := func(k, v *yaml.Node) (string, bool, error) {
		if v.Kind != yaml.SequenceNode {
			return "", false, failed
		}
		return k.Value, true, nil
	}
	var released []string
	release := func(s string) { released = append(released, s) }
	for _, data := range []string{"", "b: []\na: []\nb: []"} {
		got, err := Mapping("file", []byte(data), build, release)
		if err != nil || len(released) > 0 || data == "" && len(got) != 0 || data != "" && !slices.Equal(got, []string{"b", "a", "b"}) {
			t.Fatal(got, err)
		}
	}
	got, err := Mapping("file", []byte("a: []\nb: []\nc:"), build, release)
	if got != nil || !errors.Is(err, failed) || !strings.Contains(err.Error(), "file:3:1") || !slices.Equal(released, []string{"b", "a"}) {
		t.Fatal(got, err, released)
	}
	if _, err = Mapping("bad", []byte("[]"), build, nil); err == nil {
		t.Fatal("invalid root")
	}
}
func TestYAMLInteger(t *testing.T) {
	n, e := ParseYAML("fields", []byte("[0x10, '077 ', -2147483648, null, '', ' 1', 08, 2147483648, [], 2x]"))
	if e != nil {
		t.Fatal(e)
	}
	for i, v := range n.Content {
		got, ok := Integer(v)
		if i < 3 {
			if !ok || got != []int32{16, 63, -2147483648}[i] {
				t.Fatal(i, got)
			}
		} else if ok {
			t.Fatal(i)
		}
	}
}
