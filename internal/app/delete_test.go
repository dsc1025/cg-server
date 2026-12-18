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

func TestDeleteFlow(t *testing.T) {
	for _, failure := range []error{nil, storage.ErrCharacterMissing, errors.New("rollback")} {
		s, p, b := authServer(t, nil)
		e := p.entry
		if !e.BeginAuth("alice") || !s.table.Authenticated(e.ID, true) {
			t.Fatal("auth")
		}
		p.login.cdkey = "alice"
		a, u := net.Pipe()
		peer := network.Open(a)
		t.Cleanup(func() { u.Close(); peer.Close(); peer.Wait() })
		u.SetDeadline(time.Now().Add(3 * time.Second))
		up := s.table.Attach("up", 0, true)
		s.links[up.ID.Slot] = &link{entry: up, peer: peer}
		s.upstream = &upstream{id: up.ID}
		var calls int
		s.route.handlers["delete"] = s.deleteCharacter(func(_ context.Context, k character.Key) error {
			calls++
			if k.Account != "alice" || k.Registration != 62 {
				t.Error(k)
			}
			return failure
		})
		status, reply := s.route.route(e, e.Owner(), []byte("Godf 10 \n"), time.Now())
		if status != handled || reply != nil || e.Phase() != session.Deleting {
			t.Fatal(status, string(reply))
		}
		s.route.route(e, e.Owner(), []byte("Godf 11 \n"), time.Now())
		drainUntil(t, s.saves.queue, func() bool { return len(s.saves.queue.pending) == 0 })
		want := "oy successful  \n"
		if failure != nil {
			want = "oy failed delete\\Sfailed \n"
			if failure == storage.ErrCharacterMissing {
				want = "oy failed delete\\Sfailed\\SguildIDNotGet \n"
			}
		}
		out := make([]byte, len(want))
		if _, err := io.ReadFull(b, out); err != nil || string(out) != want || e.Phase() != session.Selecting || calls != 1 {
			t.Fatal(err, string(out), calls)
		}
		if failure != nil {
			if peer.Pending() != 0 {
				t.Fatal("broadcast on rollback")
			}
			continue
		}
		wire := "DBDeleteEntryString db_addressbook alice#62 0 0 \nDBDeleteEntryInt db_duel alice#62 0 0 \nDBDeleteEntryInt db_gold alice#62 0 0 \nBroadcast alice 10 chardelete 1 \n"
		out = make([]byte, len(wire))
		if _, err := io.ReadFull(u, out); err != nil || string(out) != wire {
			t.Fatal(err, string(out))
		}
	}
}
