package messages

import (
	_ "embed"
	"os"
)

//go:embed export.bin
var original []byte

func Export(path string) error { return os.WriteFile(path, original, 0666) }
