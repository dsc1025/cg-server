package app

import (
	"context"
	"errors"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/network"
	"github.com/dsc1025/cg-server/internal/session"
	"github.com/dsc1025/cg-server/internal/storage"
	"io"
	"net"
	"testing"
	"time"
)

func authServer(t *testing.T, fn authenticateUser) (*server, *link, net.Conn) {
	t.Helper()
	a, b := net.Pipe()
	peer := network.Open(a)
	t.Cleanup(func() { b.Close(); peer.Close(); peer.Wait() })
	b.SetDeadline(time.Now().Add(3 * time.Second))
	tab := session.NewTable(8, "", 1)
	e := tab.Attach("ip", 0, false)
	p := &link{entry: e, peer: peer, ip: "ip"}
	s := &server{table: tab, links: map[int]*link{e.ID.Slot: p}, saves: &persistence{queue: testOrdered(t, 4)}}
	s.route.handlers = map[string]handler{"authenticate": s.authentication(fn)}
	return s, p, b
}
func TestAuthQueue(t *testing.T) {
	for _, success := range []bool{true, false} {
		calls := 0
		s, p, b := authServer(t, func(ctx context.Context, name, password, ip string, limit int32) error {
			calls++
			if name != "alice" || password != "secret" || ip != "ip" || limit != 5 {
				t.Error("login arguments")
			}
			if !success {
				return errors.New("wrong password")
			}
			return nil
		})
		e := p.entry
		for range 2 {
			if status, reply := s.route.route(e, e.Owner(), []byte("JFVf user secret alice 1.0-3.7 \n"), time.Time{}); status != handled || reply != nil {
				t.Fatal(status)
			}
		}
		if e.Phase() != session.Authenticating || p.login.kind != 1 {
			t.Fatal("pending")
		}
		drainUntil(t, s.saves.queue, func() bool { return len(s.saves.queue.pending) == 0 })
		want := "whV 0  \n"
		if !success {
			want = "whV 3 faild \n"
		}
		buf := make([]byte, len(want))
		if _, err := io.ReadFull(b, buf); err != nil || string(buf) != want || calls != 1 || (e.Phase() == session.Selecting) != success {
			t.Fatal(err, string(buf), calls, e.Phase())
		}
	}
}
func TestAuthSerial(t *testing.T) {
	s, p, _ := authServer(t, func(context.Context, string, string, string, int32) error { return nil })
	e := p.entry
	s.route.route(e, e.Owner(), []byte("JFVf user secret alice x \n"), time.Time{})
	s.table.Release(e.ID)
	next := s.table.Attach("ip", 1, false)
	drainUntil(t, s.saves.queue, func() bool { return len(s.saves.queue.pending) == 0 })
	if next.ID.Slot != e.ID.Slot || next.Phase() != session.Connected || p.peer.Pending() != 0 {
		t.Fatal("stale result")
	}
}
func TestAuthTokens(t *testing.T) {
	v, p := loginFields([]string{"JFVf", "user", "12345678901234中", "alice\\Sbob", "client"})
	if v.cdkey != "alice" || p != "12345678901234" || v.clientInfo != "client" {
		t.Fatal("token boundaries")
	}
}

func TestAuthSameIP(t *testing.T) {
	q := testOrdered(t, 4)
	var order []string
	for _, name := range []string{"alice", "bob", "alice"} {
		if q.submit(orderedJob{kind: jobAUTH, ip: "ip", key: character.Key{Account: character.AccountID(name)}, work: func(context.Context) error { order = append(order, name); return nil }}) == nil {
			t.Fatal("submit")
		}
	}
	if q.pending[1].phase != waiting || q.pending[2].phase != waiting {
		t.Fatal("parallel login")
	}
	drainUntil(t, q, func() bool { return len(q.pending) == 0 })
	if len(order) != 3 || order[0] != "alice" || order[1] != "bob" || order[2] != "alice" {
		t.Fatal(order)
	}
}

func TestVersionBlocksList(t *testing.T) {
	s, p, b := authServer(t, func(context.Context, string, string, string, int32) error { return storage.ErrAccountVersion })
	e := p.entry
	s.route.route(e, e.Owner(), []byte("JFVf user secret alice x \n"), time.Time{})
	drainUntil(t, s.saves.queue, func() bool { return len(s.saves.queue.pending) == 0 })
	const want = "whV 1 faild \n"
	buf := make([]byte, len(want))
	if _, err := io.ReadFull(b, buf); err != nil || string(buf) != want || e.Phase() != session.Connected || e.List() {
		t.Fatal(err, string(buf), e.Phase())
	}
	s.route.route(e, e.Owner(), []byte("Gp \n"), time.Time{})
	if len(s.saves.queue.pending) != 0 {
		t.Fatal("list submitted")
	}
}

func TestDuplicateLoginUntilSaveCompletes(t *testing.T) {
	s, p, b := authServer(t, func(context.Context, string, string, string, int32) error { return nil })
	first := s.table.Attach("other", 0, false)
	if !first.BeginAuth("alice") || !s.table.Authenticated(first.ID, true) {
		t.Fatal("first login")
	}
	login := func(want string) {
		t.Helper()
		status, reply := s.route.route(p.entry, p.entry.Owner(), []byte("JFVf user secret alice x \n"), time.Now())
		if status != handled || reply != nil {
			t.Fatal(status, string(reply))
		}
		drainUntil(t, s.saves.queue, func() bool { return len(s.saves.queue.pending) == 0 })
		got := make([]byte, len(want))
		if _, err := io.ReadFull(b, got); err != nil || string(got) != want {
			t.Fatal(err, string(got))
		}
	}
	login("whV 3 faild \n")
	if !first.Select(1) || !s.table.Loaded(first.ID, first.Owner(), true) {
		t.Fatal("select")
	}
	login("whV 3 faild \n")
	if !s.table.Disconnect(first.ID, true) || first.Flags&session.RecoveryFlag == 0 {
		t.Fatal("disconnect")
	}
	login("whV 3 faild \n")
	if !s.table.Saved(first.ID, first.Owner(), true) {
		t.Fatal("save")
	}
	login("whV 0  \n")
}
