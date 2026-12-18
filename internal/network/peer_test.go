package network

import (
	"bytes"
	"io"
	"net"
	"testing"
	"time"
)

type short struct{ bytes.Buffer }

func (w *short) Write(b []byte) (int, error) { return w.Buffer.Write(b[:min(2, len(b))]) }
func TestPeer(t *testing.T) {
	var w short
	if writeAll(&w, []byte("abcdef")) != nil || w.String() != "abcdef" {
		t.Fatal("short write")
	}
	a, b := net.Pipe()
	defer b.Close()
	slow := Open(a)
	defer slow.Close()
	if !slow.Queue(make([]byte, BufferSize)) || slow.Queue([]byte{1}) {
		t.Fatal("unbounded backlog")
	}
	c, d := net.Pipe()
	defer d.Close()
	fast := Open(c)
	defer fast.Close()
	d.SetDeadline(time.Now().Add(2 * time.Second))
	data := []byte("abc")
	if !fast.Queue(data) || !fast.Queue([]byte("de")) {
		t.Fatal("queue")
	}
	data[0] = 'x'
	buf := make([]byte, 5)
	if _, e := io.ReadFull(d, buf); e != nil || string(buf) != "abcde" {
		t.Fatal(string(buf), e)
	}
	d.Write([]byte("a"))
	d.Write([]byte("b\nc\n"))
	d.Close()
	var all []byte
	for b := range fast.Input() {
		all = append(all, b...)
	}
	if string(all) != "ab\nc\n" {
		t.Fatal("input")
	}
	fast.Close()
	fast.Close()
	fast.Wait()
	slow.Close()
	slow.Wait()
	if fast.Queue(data) {
		t.Fatal("closed")
	}
}
