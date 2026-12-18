package app

import (
	"github.com/dsc1025/cg-server/internal/resource"
	"io"
	"testing"
)

func TestRepositoryResources(t *testing.T) {
	t.Chdir("../..")
	loaded := false
	err := run([]string{"cg-server"}, io.Discard, func(s settings, _ io.Writer) error {
		loaded = true
		if _, err := databaseConfig(s.setup); err != nil {
			return err
		}
		if _, err := networkConfig(s.setup); err != nil {
			return err
		}
		for _, key := range []string{"loginpointfile", "passivefile", "skillgroupfile", "itemmaterialextfile", "petstylefile"} {
			path := s.runtime.Paths[key]
			data, e := resource.ReadText(path, resource.YAMLCharset(key))
			if e != nil {
				return e
			}
			if _, e := resource.ParseYAML(path, data); e != nil {
				return e
			}
		}
		return nil
	})
	if err != nil || !loaded {
		t.Fatal("resource initialization", err)
	}
}
