package app

import (
	"bytes"
	"context"
	"errors"
	"github.com/dsc1025/cg-server/internal/network"
	"io"
	"net"
	"os"
	"strings"
	"testing"
	"time"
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
	if err := run([]string{"cg"}, &out, func(settings, io.Writer) error { out.WriteString("cg-server "); return nil }); err != nil || bytes.Count(out.Bytes(), []byte("cg-server ")) != 1 {
		t.Fatal("unexpected startup", diag.String())
	}
}

func (out failedOutput) Write([]byte) (int, error) { return 0, out.err }

type started chan string

func (s started) Write(b []byte) (int, error) { s <- string(b); return len(b), nil }
func TestRun(t *testing.T) {
	c := network.Config{Address: "127.0.0.1:0", Slots: 8}
	want := errors.New("closed output")
	if err := runServer(t.Context(), settings{}, c, failedOutput{want}); !errors.Is(err, want) {
		t.Fatal("lost error")
	}
	ctx, cancel := context.WithCancel(t.Context())
	defer cancel()
	ready := make(started, 1)
	done := make(chan error, 1)
	go func() { done <- runServer(ctx, settings{}, c, ready) }()
	var addr string
	select {
	case v := <-ready:
		fields := strings.Fields(v)
		addr = fields[len(fields)-1]
	case err := <-done:
		t.Fatal(err)
	case <-time.After(3 * time.Second):
		t.Fatal("startup timeout")
	}
	bound := c
	bound.Address = addr
	probe, stop := context.WithTimeout(t.Context(), 2*time.Second)
	defer stop()
	var duplicate bytes.Buffer
	if err := runServer(probe, settings{}, bound, &duplicate); err == nil || !strings.Contains(err.Error(), "游戏端口监听失败") || duplicate.Len() != 0 {
		t.Fatalf("duplicate listener reached readiness: %v %q", err, duplicate.String())
	}
	conn, err := net.DialTimeout("tcp4", addr, time.Second)
	if err != nil {
		t.Fatal(err)
	}
	defer conn.Close()
	conn.SetDeadline(time.Now().Add(2 * time.Second))
	conn.Write([]byte("Or he"))
	conn.Write([]byte("llo\nOr world\n"))
	if e := conn.(*net.TCPConn).CloseWrite(); e != nil {
		t.Fatal(e)
	}
	wantText := "LOh hello \nLOh world \n"
	b := make([]byte, len(wantText))
	if _, err = io.ReadFull(conn, b); err != nil || string(b) != wantText {
		t.Fatal(err, string(b))
	}
	cancel()
	select {
	case err := <-done:
		if err != nil {
			t.Fatal(err)
		}
	case <-time.After(2 * time.Second):
		t.Fatal("shutdown timeout")
	}
	restart, cancelRestart := context.WithCancel(t.Context())
	defer cancelRestart()
	go func() { done <- runServer(restart, settings{}, bound, ready) }()
	select {
	case line := <-ready:
		if !strings.HasSuffix(strings.TrimSpace(line), addr) {
			t.Fatal(line)
		}
	case err := <-done:
		t.Fatal("restart", err)
	case <-time.After(3 * time.Second):
		t.Fatal("restart timeout")
	}
	cancelRestart()
	select {
	case err := <-done:
		if err != nil {
			t.Fatal(err)
		}
	case <-time.After(2 * time.Second):
		t.Fatal("restart shutdown timeout")
	}
}
