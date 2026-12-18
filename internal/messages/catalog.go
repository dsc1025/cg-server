package messages

import (
	_ "embed"
	"encoding/binary"
	"github.com/dsc1025/cg-server/internal/resource"
	"gopkg.in/yaml.v3"
	"os"
)

//go:embed defaults.bin
var defaults []byte

type Catalog map[int32]string

func Load(path string) Catalog {
	entries := make(Catalog)
	for data := defaults; len(data) > 0; {
		id := binary.LittleEndian.Uint16(data)
		size := int(binary.LittleEndian.Uint16(data[2:]))
		v, err := resource.Decode(data[4:4+size], resource.CP950)
		data = data[4+size:]
		if err == nil {
			entries[int32(id)] = string(v)
		}
	}
	b, err := os.ReadFile(path)
	if err != nil {
		return entries
	}
	root, err := resource.ParseYAML(path, b)
	if err != nil {
		decoded, e := resource.Decode(b, resource.CP936)
		if e != nil {
			return entries
		}
		root, err = resource.ParseYAML(path, decoded)
	}
	if err != nil || root == nil || root.Kind != yaml.MappingNode {
		return entries
	}
	for i := 0; i < len(root.Content); i += 2 {
		id, ok := resource.Integer(root.Content[i])
		v := root.Content[i+1]
		if !ok || id < 0 || id >= 8192 || v.Kind != yaml.ScalarNode {
			break
		}
		entries[id] = v.Value
	}
	return entries
}
