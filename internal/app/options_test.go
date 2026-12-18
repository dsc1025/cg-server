package app

import (
	"bytes"
	"github.com/dsc1025/cg-server/internal/config"
	"os"
	"testing"
)

func TestOptions(t *testing.T) {
	t.Chdir(t.TempDir())
	var b bytes.Buffer
	for _, arg := range []string{"-h", "-?", "-f", "-d", "-e"} {
		b.Reset()
		if Main([]string{"cg", arg}, &b, &b) != 0 || !bytes.HasPrefix(b.Bytes(), []byte("Usage:")) {
			t.Fatal(arg)
		}
	}
	o, e := config.Parse([]string{"-d4", "-d", "-1", "-fa", "-f", "b", "--", "-h"})
	if e != nil || o.Debug != 255 || o.Setup != "b" || o.Usage {
		t.Fatal(o, e)
	}
	if Main([]string{"cg", "-d2x"}, &b, &b) != 1 {
		t.Fatal("invalid debug")
	}
	if Main([]string{"cg", "-e", "out", "-h"}, &b, &b) != 0 {
		t.Fatal("export")
	}
	data, e := os.ReadFile("out")
	if e != nil || !bytes.Contains(data, []byte("[信息]")) {
		t.Fatal("UTF-8 export", e)
	}
}
