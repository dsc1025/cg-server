package app

import (
	"testing"
	"time"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/resource"
)

func TestDuelEntryBackup(t *testing.T) {
	s, _ := visibilityServer(t)
	s.itemRoll = func(lo, hi int) int { return lo }
	p, q := s.links[0], s.links[1]
	v := s.observer(p)
	l := &v.login
	v.timers = character.NewTimers(nil)
	v.timers.Fever = 400
	l.State.HP, l.State.ForcePoint, l.State.Injury = 30, 24, 8
	l.State.DataFlags1, l.State.OtherFlags = 257, 257
	l.Status.Values = [7]int32{100, 51}
	pet := &character.Pet{Fields: [73]int32{0: 3, 9: 17, 10: 12, 38: 4, 70: 2}}
	pet.Status.Values = [7]int32{55, 41}
	pet.Equipment[2] = &character.Item{Fields: [79]int32{65: 9}}
	if !s.world.EditAssets(v.presence, l, func(l *character.Login) bool {
		l.State.DefaultPet = 1
		l.Pets = map[int]*character.Pet{1: pet}
		l.Items = []*character.Item{{Fields: [79]int32{65: 35}}}
		return true
	}) {
		t.Fatal("assets")
	}
	h, code := s.prepareDuel(p, q, time.Unix(100, 0))
	if code != 0 {
		t.Fatal(code)
	}
	if l.State.HP != 100 || l.State.ForcePoint != 25 || l.Status.Values[1] != 25 || l.State.DataFlags1 != 0 || l.State.OtherFlags != 1 || l.State.FeverHaveTime != 10800 || v.timers.Fever != 0 {
		t.Fatal("player entry")
	}
	if pet.Fields[9] != 55 || pet.Fields[10] != 20 || pet.Equipment[2].Fields[71] != 9 || l.Items[0].Fields[71] != 35 {
		t.Fatal("pet entry")
	}
	b, _ := s.world.Battle(h)
	b.Now = 120
	pet.Fields[9], l.State.HP = 1, 1
	saved := v.duelSnapshot(120)
	if saved.login.State.HP != 30 || saved.login.State.FeverHaveTime != 300 || saved.login.Pets[1].Fields[9] != 17 || saved.timers.Fever != 420 || saved.duel != nil || v.duel == nil || v.timers.Fever != 0 || pet.Fields[9] != 1 || l.State.HP != 1 {
		t.Fatal("duel save isolation")
	}
	if !s.releaseBattle(h) || l.State.HP != 30 || l.State.ForcePoint != 24 || l.Status.Values[1] != 51 || l.State.FeverHaveTime != 300 || v.timers.Fever != 420 || pet.Fields[9] != 17 || pet.Fields[10] != 12 || pet.Status.Values[1] != 41 || v.duel != nil {
		t.Fatal("restore")
	}
}

func TestBattleJoinPet(t *testing.T) {
	s, _ := visibilityServer(t)
	s.itemRoll = func(lo, hi int) int { return lo }
	p, q, r := s.links[0], s.links[1], s.links[2]
	v := s.observer(r)
	pet := &character.Pet{Fields: [73]int32{0: 3, 8: 2, 9: 20, 10: 10, 11: 100}}
	if !s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
		l.Pets = map[int]*character.Pet{2: pet}
		l.State.DefaultPet = 2
		l.State.Position = 1
		return true
	}) {
		t.Fatal("pet")
	}
	if code := s.joinBattleTarget(r, q); code != 7 {
		t.Fatal(code)
	}
	for i := 0; i < 3; i++ {
		h, code := s.prepareDuel(p, q, time.Unix(42, 0))
		if code != 0 {
			t.Fatal(code)
		}
		b, _ := s.world.Battle(h)
		if i == 1 {
			v.walk.riding = true
			if code = s.joinBattleTarget(r, q); code != -1 || v.walk.battle || b.AtPosition(16) != nil || b.AtPosition(11) != nil || v.login.State.DefaultPet != 2 {
				t.Fatal("rollback", code)
			}
			s.cfg.data.Skills = &resource.Skills{}
			s.cfg.data.Crafting = &resource.Crafting{}
		}
		if i == 2 {
			v.walk.riding = false
			pet.Flags = 1
		}
		if code = s.joinBattleTarget(r, q); code != 0 {
			t.Fatal(i, code)
		}
		a := b.AtPosition(16)
		if a == nil || a.Actor.State != 5 || a.Actor.Player != &v.login || s.joinBattleTarget(r, q) != 9 {
			t.Fatal("join", i)
		}
		switch i {
		case 0:
			e := b.AtPosition(11)
			if e == nil || e.Actor.State != 5 || e.Actor.Pet != pet || e.Actor.Owner != a.Actor.Number {
				t.Fatal("paired slot")
			}
		case 1:
			if a.Actor.Mount == nil || a.Actor.Mount.Pet != pet || a.Actor.Mount.State != 5 || b.AtPosition(11) != nil || b.Roster[1][6].Fields[0] != 101 {
				t.Fatal("mount")
			}
		case 2:
			if b.AtPosition(11) != nil || v.login.State.DefaultPet != -1 {
				t.Fatal("invalid pet")
			}
		}
		if !s.releaseBattle(h) || v.walk.battle {
			t.Fatal("release")
		}
	}
}

func TestBattleCreation(t *testing.T) {
	s, _ := visibilityServerWithBattles(t, 2)
	p, q, r := s.links[0], s.links[1], s.links[2]
	v, u, w := s.observer(p), s.observer(q), s.observer(r)
	v.walk.members[2], u.walk.follower = q.entry.ID, true
	v.trial, u.trial, w.trial = 8, 6, 7
	now := time.Unix(20, 0)
	m := s.cfg.data.Maps[resource.Location{Floor: 1}]
	m.Tiles = make([]uint16, m.Width*m.Height)
	var draws []int
	s.itemRoll = func(lo, hi int) int { draws = append(draws, hi); return hi }
	if _, code := s.prepareDuel(p, q, now); code != 10 || len(draws) != 1 || draws[0] != 2 || v.walk.battle || u.walk.battle {
		t.Fatal(code, draws)
	}
	v.login.State.DataFlags1 = 3
	h, code := s.prepareEncounter(p, now)
	b, ok := s.world.Battle(h)
	if code != 0 || !ok || b.SkillFlags&16 != 0 || b.Markers[0] != -1 || v.login.State.DataFlags1 != 2 || b.Roster[0][1].Actor.Player != &u.login || len(draws) != 1 {
		t.Fatal(code, draws)
	}
	if !s.encounterBackground(h, 1) || len(draws) != 2 || draws[1] != 5 {
		t.Fatal(draws)
	}
	if _, code = s.prepareDuel(r, q, now); code != 9 || len(draws) != 2 {
		t.Fatal(code, draws)
	}
	if !s.releaseBattle(h) || s.encounterBackground(h, 1) {
		t.Fatal("stale encounter")
	}
	u.trial = 7
	for _, tc := range []struct {
		option string
		ext    bool
		want   uint32
	}{{"1", false, 0}, {"-1", false, 16}, {"0", false, 16}, {"1", true, 16}} {
		s.cfg.primary = config.Primary{"duelmapopt": tc.option, "duelmap": "1"}
		m.Extension = nil
		if tc.ext {
			m.Extension = []byte{1}
		}
		h, code = s.prepareDuel(p, r, now)
		b, ok = s.world.Battle(h)
		if code != 0 || !ok || b.SkillFlags&16 != tc.want || b.AccountingMode != 1 || b.NextWave != -1 || b.Opponent != w.presence.Actor.Number() || b.Roster[1][0].Actor.Player != &w.login || b.Roster[0][1].Actor.Player != &u.login {
			t.Fatal(tc, code)
		}
		watch, ok := s.watchBattle(s.links[3], h, now)
		if !ok {
			t.Fatal("watch")
		}
		if _, code = s.prepareEncounter(s.links[4], now); code != 1 || s.observer(s.links[4]).walk.battle {
			t.Fatal(code)
		}
		if !s.releaseBattle(watch) || !s.releaseBattle(h) {
			t.Fatal("release")
		}
	}
	if _, code = s.prepareDuel(r, r, now); code != 9 || w.walk.battle || r.recipient.Battle != -1 {
		t.Fatal("rollback", code)
	}
	m.Battle = 1234
	s.cfg.primary = nil
	u.trial = 1
	h, code = s.prepareEncounter(p, now)
	b, ok = s.world.Battle(h)
	n := len(draws)
	if code != 0 || !ok || b.SkillFlags&16 == 0 || !s.encounterBackground(h, 1) || b.Resource != 1234 || len(draws) != n {
		t.Fatal("extended", code, draws)
	}
	if !s.releaseBattle(h) {
		t.Fatal("release encounter")
	}
}
