package network

import (
	"context"
	"net"
	"testing"
	"time"
)

func TestListen(t *testing.T) {
	c := Config{Address: "127.0.0.1:0", Slots: 8, Upstream: "127.0.0.1:0"}
	l, e := Listen(t.Context(), c)
	if e != nil {
		t.Fatal(e)
	}
	defer l.Close()
	c.Address = l.Address()
	if b, e := Listen(t.Context(), c); e == nil {
		b.Close()
		t.Fatal("duplicate listener")
	}
	peer, e := net.DialTimeout("tcp4", c.Address, time.Second)
	if e != nil {
		t.Fatal(e)
	}
	defer peer.Close()
	select {
	case conn := <-l.Incoming():
		conn.Close()
	case <-time.After(2 * time.Second):
		t.Fatal("unavailable upstream blocked accept")
	}
	l.Close()
}

func TestReconnect(t *testing.T) {
	target, e := net.Listen("tcp4", "127.0.0.1:0")
	if e != nil {
		t.Fatal(e)
	}
	defer target.Close()
	ctx, cancel := context.WithCancel(t.Context())
	defer cancel()
	l := Listener{cfg: Config{Upstream: target.Addr().String()}, upstream: make(chan net.Conn), disconnected: make(chan struct{}, 1)}
	done := make(chan struct{})
	go func() { defer close(done); l.connect(ctx, 10*time.Millisecond) }()
	for range 2 {
		select {
		case c := <-l.Upstream():
			c.Close()
			l.Disconnected()
		case <-time.After(2 * time.Second):
			t.Fatal("reconnect")
		}
	}
	cancel()
	select {
	case <-done:
	case <-time.After(time.Second):
		t.Fatal("cancel")
	}
}
