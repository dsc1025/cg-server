package game

import "testing"

func TestBattleCoverPriority(t *testing.T) {
	q, draws := targetFixture(t, 1, 2)
	a := &q.AtPosition(0).Actor
	a.Commands[0].Action = 4
	guard := q.AtPosition(10)
	guard.Actor.Commands[0].Action = 40
	guard.Actor.Commands[0].Target = 11
	target := q.AtPosition(11)
	target.Actor.Enemy.HP = 20
	auto := q.AtPosition(12)
	auto.Actor.Commands[0].Action = 2502
	auto.Fields[8] = -1
	if pos, ok := q.cover(0, 11, -1); !ok || pos != 10 || q.Roster[1][10].Fields[8] != 1 || len(*draws) != 0 {
		t.Fatal(pos, ok, draws)
	}
	if pos, ok := q.cover(0, 11, 10); !ok || pos != 12 || len(*draws) != 1 || (*draws)[0] != [2]int{0, 100} {
		t.Fatal(pos, ok, draws)
	}
	guard.Fields[69] = 1
	auto.Fields[8] = 0
	if pos, ok := q.cover(0, 11, -1); !ok || pos != -1 {
		t.Fatal(pos, ok)
	}
	auto.Actor.Commands[0].Tech = 100
	q.data.Skills.Techs[0].Text[2] = "SR:40"
	q.roll = func(lo, hi int) int { return 40 }
	if pos, ok := q.cover(0, 11, -1); !ok || pos != -1 {
		t.Fatal(pos, ok)
	}
	q.roll = func(lo, hi int) int { return 39 }
	if pos, ok := q.cover(0, 11, -1); !ok || pos != 12 {
		t.Fatal(pos, ok)
	}
}

func TestBattleStrikeSequence(t *testing.T) {
	q, _ := targetFixture(t, 1)
	s := strikeContext{battleTargets: q, rules: ReadBattleRules(nil), factor: 1, secondary: 1}
	a := &q.AtPosition(0).Actor
	a.Commands[0].Action = 4
	a.Player.Status.Values[2] = 90
	a.Player.State.Level = 10
	d := &q.AtPosition(10).Actor
	d.Commands[0].Action = 4
	guard := &q.AtPosition(11).Actor
	guard.Commands[0].Action = 40
	guard.Commands[0].Target = 10
	guard.Values[3] = 60
	guard.Enemy.Level = 5
	rolls := []int{100, 101, 200, 100, 199, 100}
	q.roll = func(lo, hi int) int {
		if len(rolls) == 0 {
			t.Fatalf("extra draw %d..%d", lo, hi)
		}
		n := rolls[0]
		rolls = rolls[1:]
		return n
	}
	if r, ok := s.strike(0, 10, 4, -1, false); !ok || r.outcome != 3 || r.dodgeRate != 100 || r.damage != 0 || r.cover != -1 {
		t.Fatal(r, ok)
	}
	if r, ok := s.strike(0, 10, 4, -1, false); !ok || r.outcome != 0 || r.target != 11 || d.LastTarget != 11 || r.criticalRate != 200 || r.damage != 108 {
		t.Fatal(r, ok)
	}
	d.ActionFlags = 0x80
	if r, ok := s.strike(0, 10, 4, -1, false); !ok || r.outcome != 1 || r.damage != 168 || d.ActionFlags != 0 || len(rolls) != 0 {
		t.Fatal(r, ok, rolls)
	}
}

func TestBattleStrikeFactors(t *testing.T) {
	q, _ := targetFixture(t)
	s := strikeContext{battleTargets: q, rules: ReadBattleRules(nil), factor: 1, secondary: 1}
	a := &q.AtPosition(0).Actor
	a.Commands[0].Action = 24
	a.Commands[0].Tech = 100
	a.Player.Status.Values[2] = 90
	d := q.AtPosition(10)
	d.Actor.Commands[0].Action = 4
	d.Actor.Values[3] = 60
	q.roll = func(lo, hi int) int {
		if hi == 10000 {
			return 10000
		}
		return 100
	}
	for i, want := range []int32{48, 32, 16, 16} {
		if r, ok := s.strike(0, 10, 4, -1, false); !ok || r.damage != want || d.Fields[42] != int32(i+1) {
			t.Fatal(i, r, ok, d.Fields[42])
		}
	}
	q.data.Skills.Techs[0].Text[2] = "AR:50 DD:30 DD2:-25"
	a.Commands[0].Action = 4003
	s.factor = 1
	if r, ok := s.strike(0, 10, 4, -1, false); !ok || r.damage != 81 {
		t.Fatal(r, ok)
	}
	d.Actor.Commands[0].Action = 1
	if r, ok := s.strike(0, 10, 4, -1, false); !ok || r.damage != 140 {
		t.Fatal(r, ok)
	}
	if r, ok := s.strike(0, 10, 4, -1, true); !ok || r.damage != 54 {
		t.Fatal(r, ok)
	}
	q.data.Progression.Battle = [][20]int32{{2: 125, 6: 67, 18: 100}}
	a.TypeState, a.Treatment, a.Commands[0].Action = 1, 1, 4
	d.Actor.TypeState, d.Actor.Treatment, d.Actor.Commands[0].Action = 1, 1, 4
	if r, ok := s.strike(0, 10, 4, -1, false); !ok || r.damage != 90 {
		t.Fatal(r, ok)
	}
}
