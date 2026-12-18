package app

import (
	"context"
	"github.com/dsc1025/cg-server/internal/session"
	"github.com/dsc1025/cg-server/internal/storage"
	"io"
	"testing"
	"time"
)

type selectProbe struct {
	locked, unlocked storage.Lock
	err              error
}

func (p *selectProbe) SelectCharacter(_ context.Context, l storage.Lock, _ string, _ int32, _ int) (storage.Selected, error) {
	p.locked = l
	return storage.Selected{Lock: l}, p.err
}
func (p *selectProbe) UnlockSelection(_ context.Context, l storage.Lock) error {
	p.unlocked = l
	return nil
}
func TestSelectOwnership(t *testing.T) {
	for _, mode := range []string{"success", "disconnect", "drain", "assembly failure", "locked"} {
		t.Run(mode, func(t *testing.T) {
			s, p, b := authServer(t, nil)
			e := p.entry
			s.cfg.setup.Text = map[string]string{"gameservname": "test"}
			if !e.BeginAuth("alice") || !s.table.Authenticated(e.ID, true) {
				t.Fatal("auth")
			}
			db := new(selectProbe)
			if mode == "locked" {
				db.err = storage.AccountLocked{Server: "other"}
			}
			calls := 0
			s.route.handlers["select"] = s.selectCharacter(db, func(_ *link, selected storage.Selected, options [2]int32) bool {
				calls++
				if options != [2]int32{10, 11} {
					t.Fatal(options)
				}
				return mode == "success" && s.table.Loaded(e.ID, selected.Lock.Key, true)
			})
			status, data := s.route.route(e, e.Owner(), []byte("emRV 7 a b \n"), time.Now())
			if status != handled || data != nil || e.Phase() != session.Loading {
				t.Fatal(status, string(data))
			}
			s.route.route(e, e.Owner(), []byte("emRV 9 a b \n"), time.Now())
			if len(s.saves.queue.pending) != 1 || e.Owner().Registration != 7 {
				t.Fatal("overlapping selection")
			}
			if mode == "disconnect" {
				s.table.Disconnect(e.ID, false)
				next := s.table.Attach("ip", 0, false)
				s.links[next.ID.Slot] = &link{entry: next}
			}
			s.draining = mode == "drain"
			drainUntil(t, s.saves.queue, func() bool { return len(s.saves.queue.pending) == 0 })
			if db.locked.Key.Registration != 7 || db.locked.Server != "test" {
				t.Fatal(db.locked)
			}
			if mode == "success" || mode == "locked" {
				if db.unlocked != (storage.Lock{}) {
					t.Fatal("wrong unlock")
				}
			} else if db.unlocked != db.locked {
				t.Fatal("leak")
			}
			if mode == "success" && (!e.Owns(db.locked.Key) || calls != 1) {
				t.Fatal("owner")
			}
			if (mode == "disconnect" || mode == "drain") && calls != 0 {
				t.Fatal("stale delivery")
			}
			if mode == "assembly failure" || mode == "locked" {
				want := "hPUd failed load\\Sfailed \n"
				if mode == "locked" {
					want = "hPUd failed locked \n"
				}
				out := make([]byte, len(want))
				if _, err := io.ReadFull(b, out); err != nil || string(out) != want || e.Phase() != session.Selecting {
					t.Fatal(string(out), err)
				}
			}
		})
	}
}
