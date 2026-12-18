package resource

import (
	"fmt"
	"gopkg.in/yaml.v3"
	"strconv"
	"strings"
)

func ParseYAML(path string, data []byte) (*yaml.Node, error) {
	var doc yaml.Node
	if err := yaml.Unmarshal(data, &doc); err != nil {
		return nil, fmt.Errorf("%s: %w", path, err)
	}
	if len(doc.Content) == 0 {
		return nil, nil
	}
	return doc.Content[0], nil
}
func Integer(n *yaml.Node) (int32, bool) {
	if n == nil || n.Kind != yaml.ScalarNode || n.ShortTag() == "!!null" {
		return 0, false
	}
	s := strings.TrimRight(n.Value, " \r\n\t\v\f")
	sign := ""
	if len(s) > 0 && (s[0] == '-' || s[0] == '+') {
		sign = s[:1]
		s = s[1:]
	}
	base := 10
	if strings.HasPrefix(s, "0") {
		base = 8
		if strings.HasPrefix(s, "0x") || strings.HasPrefix(s, "0X") {
			base = 16
			s = s[2:]
		}
	}
	if len(s) == 0 || s[0] == '-' || s[0] == '+' {
		return 0, false
	}
	v, e := strconv.ParseInt(sign+s, base, 32)
	if e != nil {
		return 0, false
	}
	return int32(v), true
}

// Mapping preserves duplicate keys and input order. A skipped entry returns keep=false.
func Mapping[T any](path string, data []byte, build func(key, value *yaml.Node) (item T, keep bool, err error), release func(T)) ([]T, error) {
	root, err := ParseYAML(path, data)
	if err != nil || root == nil {
		return nil, err
	}
	if root.Kind != yaml.MappingNode {
		return nil, fmt.Errorf("%s:%d:%d: expected mapping", path, root.Line, root.Column)
	}
	var items []T
	for i := 0; i < len(root.Content); i += 2 {
		key, value := root.Content[i], root.Content[i+1]
		item, keep, e := build(key, value)
		if e != nil {
			if release != nil {
				if keep {
					release(item)
				}
				for j := len(items) - 1; j >= 0; j-- {
					release(items[j])
				}
			}
			return nil, fmt.Errorf("%s:%d:%d: entry %d: %w", path, key.Line, key.Column, i/2+1, e)
		}
		if keep {
			items = append(items, item)
		}
	}
	return items, nil
}
