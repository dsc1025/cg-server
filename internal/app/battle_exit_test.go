package app

import (
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/resource"
)

func exitDuel(t *testing.T, s *server, start int) battleHandle {
	t.Helper()
	s.cfg.data.Crafting = &resource.Crafting{}
	h := pollDuel(t, s, start)
	b, _ := s.world.Battle(h)
	for side := range 2 {
		a := &b.Roster[side][0].Actor.Player.State
		a.DefaultPet, a.Level, a.DuelPoint = -1, 10, 100
	}
	b.SkillFlags = 4
	if !s.initializeBattle(h) {
		t.Fatal("init")
	}
	return h
}

func TestBattleExitRetry(t *testing.T) {
	s, _ := visibilityServerWithBattles(t, 1)
	h := exitDuel(t, s, 0)
	b, _ := s.world.Battle(h)
	first, second := s.observer(s.links[0]), s.observer(s.links[1])
	a := &second.login.State
	a.Penalty, a.HP = 6, 0
	a.DataFlags1 |= 1
	b.ExperienceTotal = 100
	b.Roster[1][0].Actor.ExperienceCredit = 10
	for range 2 {
		if s.releaseBattle(h) || first.walk.battle || !second.walk.battle || a.HP != 1 || a.DataFlags1&1 != 0 || b.ExperienceTotal != 90 {
			t.Fatal(first.walk.battle, second.walk.battle, a.HP, a.DataFlags1, b.ExperienceTotal)
		}
	}
	a.Penalty = 0
	if !s.releaseBattle(h) || second.walk.battle || second.battleReturn != 2 || s.links[1].recipient.Battle != -1 {
		t.Fatal("retry")
	}
}

func TestBattleExitLogout(t *testing.T) {
	s, _ := visibilityServerWithBattles(t, 1)
	h := exitDuel(t, s, 0)
	b, _ := s.world.Battle(h)
	p := s.links[0]
	v := s.observer(p)
	v.login.State.Penalty = 6
	if !s.leaveCombat(p.entry.ID, v, true) || v.walk.battle || v.login.State.DuelPoint != 80 || b.Roster[1][0].Actor.ExperienceCredit != 10 || b.SkillFlags&2 == 0 {
		t.Fatal(v.walk.battle, v.login.State.DuelPoint, b.Roster[1][0].Actor.ExperienceCredit, b.SkillFlags)
	}
	if s.leaveCombat(p.entry.ID, v, true) || v.login.State.DuelPoint != 80 || !s.releaseBattle(h) {
		t.Fatal("duplicate")
	}
}

func TestBattleExitBrokenWatcher(t *testing.T) {
	s, _ := visibilityServerWithBattles(t, 3)
	h := pollDuel(t, s, 0)
	watch, ok := s.watchBattle(s.links[2], h, time.Unix(200, 0))
	if !ok {
		t.Fatal("watch")
	}
	w, _ := s.world.Battle(watch)
	w.PreviousWatcher = watch
	w.Watcher = watch
	other := pollDuel(t, s, 3)
	for i := range 2 {
		if err := s.tickBattles(game.Tick{Wall: time.Unix(201+int64(i), 0)}); err != nil {
			t.Fatal(err)
		}
	}
	for _, key := range []battleHandle{h, watch} {
		if _, live := s.world.Battle(key); live {
			t.Fatal("orphan")
		}
	}
	if s.observer(s.links[2]).walk.battle || s.observer(s.links[3]).battle != other {
		t.Fatal("watch isolation")
	}
}

func TestBattleExitIsolation(t *testing.T) {
	s, _ := visibilityServerWithBattles(t, 2)
	bad := exitDuel(t, s, 0)
	b, _ := s.world.Battle(bad)
	b.Phase, b.Round, b.Winner = 3, 1, 0
	a := s.observer(s.links[0])
	a.login.State.Penalty = 6
	good := pollDuel(t, s, 2)
	g, _ := s.world.Battle(good)
	for i := range 2 {
		g.Roster[i][0].Actor.Player.State.DefaultPet = -1
		g.Roster[i][0].Actor.Player.State.Level = 10
	}
	tick := func(sec int64) {
		t.Helper()
		if err := s.tickBattles(game.Tick{Wall: time.Unix(sec, 0)}); err != nil {
			t.Fatal(err)
		}
	}
	tick(201)
	if !b.AbortPending || !a.walk.battle || g.Phase != 2 || s.world.SettleBattleRewards(bad, s.cfg.data, s.cfg.primary) {
		t.Fatal(b.AbortPending, a.walk.battle, g.Phase)
	}
	points := a.login.State.DuelPoint
	tick(202)
	if _, live := s.world.Battle(bad); live || a.walk.battle || a.login.State.DuelPoint != points || s.links[0].recipient.Battle != -1 {
		t.Fatal("reclaim")
	}
	if other, live := s.world.Battle(good); !live || other != g || g.AbortPending || s.observer(s.links[2]).battle != good || s.links[2].entry.Closing {
		t.Fatal("other")
	}
	a.login.State.Penalty = 0
	fresh := exitDuel(t, s, 0)
	if fresh == bad || fresh.Number() != bad.Number() || s.releaseBattle(bad) || !s.releaseBattle(fresh) || !s.releaseBattle(good) {
		t.Fatal("reuse")
	}
}
