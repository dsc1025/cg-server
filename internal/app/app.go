package app

import (
	"fmt"
	"io"
	"runtime"
)

func Run(stdout io.Writer) error {
	platform := runtime.GOOS + "/" + runtime.GOARCH
	_, err := fmt.Fprintf(stdout, "cg-server %s (%s)\n", platform, runtime.Version())
	return err
}
