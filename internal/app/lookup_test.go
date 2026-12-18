package app

import (
	"context"
	"github.com/dsc1025/cg-server/internal/messages"
	"io"
	"testing"
)

type lookupProbe struct{ calls int }

func (d *lookupProbe) LookupAccount(_ context.Context, _ string, key bool) (string, error) {
	d.calls++
	if key {
		return "a b\nc", nil
	}
	return "", nil
}
func (d *lookupProbe) ChangeAccountID(context.Context, string, string) error { d.calls++; return nil }
func TestLookupReplies(t *testing.T) {
	s, p, b := setupActor(t)
	s.cfg.messages = messages.Catalog{1415: "missing %s"}
	db := new(lookupProbe)
	for _, tc := range []struct{ cmd, want string }{{"cdkeysearch", "Zd a\\Sb \nZd c \n"}, {"isaosearch", "Zd missing\\Sid \n"}} {
		if s.lookupTask(db, p.entry, true, tc.cmd, []string{"id"}) != "queued" {
			t.Fatal(tc)
		}
		drainUntil(t, s.saves.queue, func() bool { return len(s.saves.queue.pending) == 0 })
		buf := make([]byte, len(tc.want))
		if _, err := io.ReadFull(b, buf); err != nil || string(buf) != tc.want {
			t.Fatal(err, string(buf))
		}
	}
	s.saves.players[p.entry.ID].stopAccount()
	s.lookupTask(db, p.entry, true, "changeisaoid", []string{"alice", "other"})
	p.entry.Logout()
	drainUntil(t, s.saves.queue, func() bool { return len(s.saves.queue.pending) == 0 })
	if db.calls != 2 {
		t.Fatal("offline mutation")
	}
}
