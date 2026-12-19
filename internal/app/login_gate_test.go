package app

import (
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
	"github.com/dsc1025/cg-server/internal/session"
	"github.com/dsc1025/cg-server/internal/storage"
)

func TestLoginGateBindings(t *testing.T) {
	s := walkServer(t)
	p := s.links[0]
	v := s.observer(p)
	a := &v.login.State
	a.GuildID = -1
	s.cfg.messages = map[int32]string{616: "returned", 617: "denied"}
	s.cfg.data.Travel.Points = resource.LoginPoints{-1: {{0, 2, 45, 34}}}
	r := router{handlers: map[string]handler{"login_gate": s.receiveLoginGate}}
	now := time.Unix(200, 0)
	h := pollDuel(t, s, 0)
	for i := range 3 {
		if i == 1 {
			s.loginGate.daily = &character.Timers{MaxHours: 6}
		}
		if i == 2 {
			a.GuildID = 4
		}
		status, msg := r.route(p.entry, p.owner, []byte("lO \n"), now)
		if i < 2 && (status != handled || string(msg) != "Zd denied \n") || i == 2 && (status != failed || len(msg) > 0) || v.battle != h || !v.walk.battle || a.LastSaveTime != 0 || !p.entry.Owns(p.owner) {
			t.Fatal(i, status, string(msg), a.LastSaveTime)
		}
	}
}

func TestLoginGateSequence(t *testing.T) {
	for _, tc := range []struct {
		save, point bool
		status      outcome
		msg         string
	}{
		{true, true, handled, "returned"}, {false, true, failed, "returned"}, {true, false, handled, "denied"},
	} {
		s, v, _ := cardFixture(t, "")
		p, q := s.links[0], s.links[1]
		u := s.observer(q)
		a := &v.login.State
		now := time.Date(2026, 12, 18, 12, 0, 0, 0, time.Local)
		n := int32(now.Unix())
		s.cfg.messages[616], s.cfg.messages[617] = "returned", "denied"
		s.cfg.data.Travel.Points = resource.LoginPoints{-1: {{0, 2, 45, 34}}}
		if !tc.point {
			s.cfg.data.Travel.Points[-1] = nil
		}
		a.GuildID, a.DataFlags1, a.OtherFlags = -1, 8|16|4|256, 0x64
		a.Fame, a.FameAutoDownTime, a.FeverResetTime = 110000, n-7201, n-86400
		v.timers.Fever = n + 60
		v.walk.riding = true
		v.walk.members[0], u.walk.follower = q.entry.ID, true
		v.login.Items[8].Fields[52], v.login.Items[8].Fields[53] = 1, 1
		timers := character.NewTimers(nil)
		var order string
		var saved character.State
		s.loginGate = loginGateContext{daily: &timers, dailyUpdated: func(w *player, days int32) {
			if w != v || days != 1 || a.Fame != 109998 || a.FeverHaveTime != 3660 || !v.walk.riding || v.login.Items[8] == nil || !u.walk.follower {
				t.Fatal("daily", days, a.Fame, a.FeverHaveTime)
			}
			order += "D"
		}, goldRank: func(w *player) bool {
			if w != v || v.walk.riding || v.login.Items[8] != nil || u.walk.follower || a.DataFlags1&16 != 0 || a.OtherFlags&0x64 != 0 || a.LastSaveTime != 0 {
				t.Fatal("rank")
			}
			order += "R"
			return true
		}, save: func(id session.ID) bool {
			if id != p.entry.ID || a.LastSaveTime != n || a.Floor != 1 {
				t.Fatal("save")
			}
			saved = *a
			order += "S"
			return tc.save
		}}
		status, msg := s.receiveLoginGate(request{entry: p.entry, now: now})
		if status != tc.status || string(msg) != "Zd "+tc.msg+" \n" || order != "DRS" || !p.entry.Owns(p.owner) || v.timers.Fever != 0 {
			t.Fatal(tc, status, string(msg), order)
		}
		if tc.point {
			if a.Floor != 2 || a.X != 45 || a.Y != 34 || cell(q).Floor != 1 {
				t.Fatal("move", cell(p), cell(q))
			}
			if _, err := (positionRules{data: s.cfg.data}).resolve(&saved, uint32(n+1), false); err != nil || saved.Floor != 2 || saved.X != 45 || saved.Y != 34 {
				t.Fatal("relogin", err)
			}
		} else if a.Floor != 1 {
			t.Fatal("missing point")
		}
	}
}

func TestLoginGateCheckpoints(t *testing.T) {
	s := walkServer(t)
	p := s.links[0]
	v := s.observer(p)
	v.login.State.GuildID = -1
	v.login.State.Level = 10
	v.bundle.Main[265] = storage.Cell{Text: string(p.owner.Account), Valid: true}
	v.bundle.Main[49] = storage.Cell{Text: "1", Valid: true}
	db := &entryStore{locked: v.lock}
	s.saves.db, s.saves.table, s.saves.queue = db, s.table, testOrdered(t, 3)
	s.cfg.data.Skills = &resource.Skills{}
	s.cfg.data.Crafting = &resource.Crafting{}
	s.cfg.data.Travel.Points = resource.LoginPoints{-1: {{0, 2, 45, 34}}}
	s.cfg.messages = map[int32]string{616: "ok"}
	timers := character.NewTimers(nil)
	s.loginGate.daily = &timers
	origin := cell(p)
	dest := game.Cell{Floor: 2, X: 45, Y: 34}
	status, msg := s.receiveLoginGate(request{entry: p.entry, now: time.Now()})
	if status != handled || string(msg) != "Zd ok \n" || v.checkpoint == nil || cell(p) != dest {
		t.Fatal(status, string(msg), cell(p))
	}
	drainUntil(t, s.saves.queue, func() bool { return v.checkpoint == nil })
	if len(db.checkpoints) != 2 || db.checkpoints[0] != origin || db.checkpoints[1] != dest || db.saves != 0 || !p.entry.Owns(p.owner) {
		t.Fatal(db.checkpoints, db.saves)
	}
}

func TestLoginGateBattle(t *testing.T) {
	s := walkServer(t)
	h := exitDuel(t, s, 0)
	p := s.links[0]
	v := s.observer(p)
	a := &v.login.State
	a.GuildID = -1
	s.cfg.messages = map[int32]string{616: "returned"}
	s.cfg.data.Travel.Points = resource.LoginPoints{-1: {{0, 2, 45, 34}}}
	timers := character.NewTimers(nil)
	saved := false
	s.loginGate = loginGateContext{daily: &timers, battleExit: s.leaveCombat, save: func(id session.ID) bool {
		saved = id == p.entry.ID && !v.walk.battle && a.DuelPoint == 80 && v.battleReturn == 0 && a.Floor == 1
		return saved
	}}
	status, msg := s.receiveLoginGate(request{entry: p.entry, now: time.Unix(205, 0)})
	if status != handled || !saved || string(msg) != "Zd returned \n" || a.Floor != 2 || s.observer(s.links[1]).battle != h || !p.entry.Owns(p.owner) {
		t.Fatal(status, string(msg), saved, a.Floor, a.DuelPoint)
	}
}
