package main

import (
	"fmt"
	"os"

	"github.com/dsc1025/cg-server/internal/app"
)

func main() {
	if err := app.Run(os.Stdout); err != nil {
		fmt.Fprintln(os.Stderr, "cg-server:", err)
		os.Exit(1)
	}
}
