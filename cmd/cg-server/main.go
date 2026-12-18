package main

import (
	"github.com/dsc1025/cg-server/internal/app"
	"os"
)

func main() { os.Exit(app.Main(os.Args, os.Stdout, os.Stderr)) }
