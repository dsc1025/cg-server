package app

import (
	"go/parser"
	"go/token"
	"io/fs"
	"path/filepath"
	"strconv"
	"strings"
	"testing"
)

func TestPackageBoundaries(t *testing.T) {
	root := filepath.Join("..", "..")
	for _, dir := range []string{"cmd", "internal"} {
		err := filepath.WalkDir(filepath.Join(root, dir), func(path string, entry fs.DirEntry, err error) error {
			if err != nil || entry.IsDir() || !strings.HasSuffix(path, ".go") {
				return err
			}
			file, err := parser.ParseFile(token.NewFileSet(), path, nil, parser.ImportsOnly)
			if err != nil {
				return err
			}
			rel, err := filepath.Rel(root, path)
			if err != nil {
				return err
			}
			from := strings.Split(filepath.ToSlash(rel), "/")[1]
			for _, spec := range file.Imports {
				name, err := strconv.Unquote(spec.Path.Value)
				if err != nil {
					return err
				}
				if !allowedImport(from, name) {
					t.Errorf("%s imports %s", rel, name)
				}
			}
			return nil
		})
		if err != nil {
			t.Fatal(err)
		}
	}
}

func allowedImport(from, name string) bool {
	const module = "github.com/dsc1025/cg-server/"
	switch {
	case name == "C", strings.Contains(strings.ToLower(name), "sqlite"), strings.HasPrefix(name, module+"cmd/"):
		return false
	case strings.HasPrefix(name, "database/sql"), strings.HasPrefix(name, "github.com/go-sql-driver/mysql"):
		return from == "storage" || from == "app"
	case name == "net", strings.HasPrefix(name, "net/"):
		return from == "network" || from == "app" || from == "storage"
	}
	path, local := strings.CutPrefix(name, module+"internal/")
	if !local {
		return true
	}
	to, _, _ := strings.Cut(path, "/")
	if from == "cg-server" {
		return to == "app"
	}
	if from == to || from == "app" {
		return true
	}
	switch to {
	case "app", "network", "protocol", "storage", "game":
		return false
	}
	return from != "network" && from != "protocol"
}
