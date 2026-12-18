package messages

import (
	_ "embed"
	"github.com/dsc1025/cg-server/internal/resource"
	"os"
)

//go:embed export.bin
var original []byte

func Export(path string) error {
	b, err := resource.Decode(original, resource.CP936)
	if err != nil {
		return err
	}
	return os.WriteFile(path, b, 0666)
}
