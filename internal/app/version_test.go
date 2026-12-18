package app

import (
	"context"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/session"
	"io"
	"testing"
	"time"
)

type versionProbe struct{ calls int }

func (v *versionProbe) SetTrial(context.Context, string, int32) error { v.calls++; return nil }
func (v *versionProbe) Upgrade(context.Context, string, string, int32, int32) error {
	v.calls++
	return nil
}
func (v *versionProbe) ResetProduct(context.Context, string) error { v.calls++; return nil }
func setupActor(t *testing.T) (*server, *link, io.Reader) {
	s, p, b := authServer(t, nil)
	e := p.entry
	if !e.BeginAuth("alice") || !s.table.Authenticated(e.ID, true) || !e.Select(1) || !s.table.Loaded(e.ID, e.Owner(), true) {
		t.Fatal("actor")
	}
	p.owner = e.Owner()
	s.saves.players = map[session.ID]*player{e.ID: {trial: 8}}
	s.saves.players[e.ID].login.State.CDKey = string(p.owner.Account)
	s.saves.players[e.ID].login.State.Debugger = 1
	return s, p, b
}
func TestAccountActorDebugger(t *testing.T) {
	s, p, _ := setupActor(t)
	state := &s.saves.players[p.entry.ID].login.State
	state.Debugger = 0
	if s.accountActor(p.entry, true) != nil {
		t.Fatal("ordinary character authorized")
	}
	state.Debugger = 1
	state.CDKey = "other"
	if s.accountActor(p.entry, true) != nil {
		t.Fatal("mismatched character authorized")
	}
	state.CDKey = string(p.owner.Account)
	if s.accountActor(p.entry, false) != nil || s.accountActor(p.entry, true) != p {
		t.Fatal("debugger permission")
	}
}
func TestVersionTask(t *testing.T) {
	s, p, b := setupActor(t)
	db := new(versionProbe)
	for _, tc := range []struct {
		cmd   string
		args  []string
		reply string
	}{{"settrial", []string{"1"}, "Account TrialFlg saved: 1 (next login)."}, {"verup", []string{"4", "key"}, "Account upgraded (next login)."}, {"resetverupkey", []string{"key"}, "Product key reset."}} {
		if s.versionTask(db, p.entry, false, tc.cmd, tc.args, time.Now()) != "" || s.versionTask(db, p.entry, true, tc.cmd, nil, time.Now()) == "queued" {
			t.Fatal("unauthorized or invalid")
		}
		if s.versionTask(db, p.entry, true, tc.cmd, tc.args, time.Now()) != "queued" {
			t.Fatal(tc)
		}
		drainUntil(t, s.saves.queue, func() bool { return len(s.saves.queue.pending) == 0 })
		want := "zdr -1 " + protocol.Escape("P|"+tc.reply) + " 0 0 \n"
		out := make([]byte, len(want))
		if _, err := io.ReadFull(b, out); err != nil || string(out) != want {
			t.Fatal(err, string(out))
		}
	}
	if db.calls != 3 || s.saves.players[p.entry.ID].trial != 8 {
		t.Fatal("live version modified")
	}
	s.versionTask(db, p.entry, true, "setversion", []string{"8"}, time.Now())
	p.entry.Logout()
	p.entry.Closing = true
	drainUntil(t, s.saves.queue, func() bool { return len(s.saves.queue.pending) == 0 })
}
