package app

import (
	"bufio"
	"context"
	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/network"
	"github.com/dsc1025/cg-server/internal/session"
	"io"
	"net"
	"testing"
	"time"
)

func TestUpstream(t *testing.T) {
	id := session.ID{Slot: 1, Serial: 2}
	calls := 0
	u := upstream{id: id, locked: func(k string) bool { return k == "held" }, unlock: func(session.ID, string) bool { calls++; return true }, deliver: func(session.ID, []string) bool { calls++; return true }}
	if string(u.login("g s", "x", 62)) != "ACServerLogin g\\Ss x 10 \n" || string(u.check("s", "a")) != "ACUCheckReq s a \n" {
		t.Fatal("login")
	}
	if got, _ := u.receive(session.ID{}, []byte("Message a\n")); got != failed || calls != 0 {
		t.Fatal("late")
	}
	for range 2 {
		_, b := u.receive(id, []byte("Broadcast a Z online\n"))
		if string(b) != "DBGetEntryString db_addressbook a#61 0 0 \n" {
			t.Fatal(string(b))
		}
	}
	u.receive(id, []byte("ACUCheck held\n"))
	u.receive(id, []byte("ACUCheck free\n"))
	_, b := u.receive(id, []byte("Message from 1 dest 2 msg 0 0 a\n"))
	if string(b) != "MessageAck dest 2 successful a \n" || calls != 2 {
		t.Fatal(string(b), calls)
	}
}

func TestUpstreamBudget(t *testing.T) {
	a, b := net.Pipe()
	defer b.Close()
	p := network.Open(a)
	defer p.Close()
	tab := session.NewTable(3, "", 2)
	entry := tab.Attach("a", 0, true)
	calls := 0
	srv := server{cfg: settings{setup: config.Setup{Numbers: map[string]int32{"saacreadnum": 1}}}, upstream: &upstream{id: entry.ID, deliver: func(session.ID, []string) bool { calls++; return true }}}
	link := &link{entry: entry, peer: p}
	link.stream.Upstream = true
	link.stream.Append([]byte("DBGetEntryString a\nDBGetEntryString b\nDBGetEntryString c\n"))
	if !srv.advance(link, time.Now()) || calls != 2 || !srv.advance(link, time.Now()) || calls != 3 {
		t.Fatal(calls)
	}
}

func TestStreamBackpressure(t *testing.T) {
	a, b := net.Pipe()
	defer b.Close()
	peer := network.Open(a)
	defer peer.Close()
	p := &link{peer: peer, entry: session.NewTable(8, "", 0).Attach("ip", 1, false)}
	if err := p.stream.Append(append([]byte("yp\n"), make([]byte, network.BufferSize-4)...)); err != nil {
		t.Fatal(err)
	}
	p.remainder = []byte("x\nyp\n")
	s := server{}
	if !s.advance(p, time.Unix(2, 0)) || string(p.remainder) != "\nyp\n" || p.stream.Available() != 3 {
		t.Fatal("overflow discarded unread packets")
	}
}

func TestUpstreamHandshake(t *testing.T) {
	mock, err := net.ListenTCP("tcp4", &net.TCPAddr{IP: net.IPv4(127, 0, 0, 1)})
	if err != nil {
		t.Fatal(err)
	}
	defer mock.Close()
	mock.SetDeadline(time.Now().Add(3 * time.Second))
	setup := config.Setup{Text: map[string]string{"acserv": "127.0.0.1", "gameservname": "local test", "acpasswd": "fixture"}, Numbers: map[string]int32{"servernumber": 62, "acservport": int32(mock.Addr().(*net.TCPAddr).Port), "fdnum": 8, "port": 0, "saacreadnum": 3}}
	c, err := networkConfig(setup)
	if err != nil {
		t.Fatal(err)
	}
	if c.Upstream != "" {
		t.Fatal("legacy setup unexpectedly enabled upstream")
	}
	c.Upstream = mock.Addr().String()
	c.Address = "127.0.0.1:0"
	ctx, cancel := context.WithCancel(t.Context())
	defer cancel()
	done := make(chan error, 1)
	go func() { done <- runServer(ctx, settings{setup: setup}, c, io.Discard) }()
	conn, err := mock.Accept()
	if err != nil {
		t.Fatal(err)
	}
	defer conn.Close()
	conn.SetDeadline(time.Now().Add(3 * time.Second))
	reader := bufio.NewReader(conn)
	if line, e := reader.ReadString('\n'); e != nil || line != "ACServerLogin local\\Stest fixture 10 \n" {
		t.Fatal("wrong handshake", e)
	}
	if _, e := io.WriteString(conn, "ACServerLogin successful ok \nBroadcast user a online \nBroadcast user a online \n"); e != nil {
		t.Fatal(e)
	}
	for range 2 {
		if line, e := reader.ReadString('\n'); e != nil || line != "DBGetEntryString db_addressbook user#10 0 0 \n" {
			t.Fatal("wrong query", e)
		}
	}
	cancel()
	select {
	case err := <-done:
		if err != nil {
			t.Fatal(err)
		}
	case <-time.After(3 * time.Second):
		t.Fatal("stop timeout")
	}
}

func TestStandaloneConfig(t *testing.T) {
	c, err := networkConfig(config.Setup{
		Text:    map[string]string{"gameservname": "local"},
		Numbers: map[string]int32{"servernumber": 1, "fdnum": 8, "port": 19032},
	})
	if err != nil || c.Upstream != "" || c.Address != ":19032" {
		t.Fatal(c, err)
	}
}
