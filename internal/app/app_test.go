package app

import (
	"bytes"
	"errors"
	"os"
	"testing"
)

type failedOutput struct{ err error }

func TestEntry(t *testing.T) {
	t.Chdir(t.TempDir())
	var out, diag bytes.Buffer
	if Main([]string{"cg"}, &out, &diag) != 1 || diag.Len() == 0 || out.Len() != 0 {
		t.Fatal("missing setup")
	}
	if err := os.WriteFile("setup.cf", []byte("dbquenum=1\nauthquenum=1\n"), 0600); err != nil {
		t.Fatal(err)
	}
	if Main([]string{"cg"}, &out, &diag) != 0 || bytes.Count(out.Bytes(), []byte("cg-server ")) != 1 {
		t.Fatal("unexpected startup", diag.String())
	}
}

func (out failedOutput) Write([]byte) (int, error) { return 0, out.err }

func TestRun(t *testing.T) {
	var out bytes.Buffer
	if err := serve(settings{}, &out); err != nil || !bytes.HasPrefix(out.Bytes(), []byte("cg-server ")) {
		t.Fatal("missing startup information", err)
	}
	want := errors.New("closed output")
	if err := serve(settings{}, failedOutput{want}); !errors.Is(err, want) {
		t.Fatal("lost output error", err)
	}
}
