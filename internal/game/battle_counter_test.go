package game

import "testing"

func TestCounterTriggerThresholds(t *testing.T) {
	q, draws := targetFixture(t)
	a := &q.AtPosition(0).Actor
	d := &q.AtPosition(10).Actor
	a.Commands[0].Action, d.Commands[0].Action = 4, 4
	a.Player.Status.Modifiers[4] = 48
	q.roll = func(lo, hi int) int { return 49 }
	if yes, ok := q.counterTrigger(0, 10); !ok || yes {
		t.Fatal(yes, ok)
	}
	d.Commands[0].Action = 64
	if yes, ok := q.counterTrigger(0, 10); !ok || !yes {
		t.Fatal(yes, ok)
	}
	q.roll = func(lo, hi int) int { t.Fatal("unexpected draw"); return lo }
	d.Enemy.Weapon = 4
	if yes, ok := q.counterTrigger(0, 10); !ok || yes {
		t.Fatal(yes, ok)
	}
	d.Enemy.Weapon = 0
	q.AtPosition(0).Fields[67] = 1
	if yes, ok := q.counterTrigger(0, 10); !ok || yes {
		t.Fatal(yes, ok)
	}
	q.AtPosition(0).Fields[67] = 0
	a.ActionFlags = 0x80
	calls := 0
	q.selection = func() uint32 {
		calls++
		if calls == 1 {
			return 0
		}
		return 1
	}
	if yes, ok := q.counterTrigger(0, 10); !ok || yes || calls != 2 || len(*draws) != 0 {
		t.Fatal(yes, ok, calls)
	}
	a.Commands[0].Action = 42
	if rate, ok := q.counterRate(a, BattleView{Kind: 1, Luck: 2, Weapon: 2}); !ok || rate != 136 {
		t.Fatal(rate, ok)
	}
}

func TestCounterStrikeOverrides(t *testing.T) {
	q, _ := targetFixture(t)
	s := strikeContext{battleTargets: q, rules: ReadBattleRules(nil), factor: 0.378}
	e := q.AtPosition(0)
	a, d := &e.Actor, &q.AtPosition(10).Actor
	a.Commands[0].Action, d.Commands[0].Action = 2502, 4
	a.Player.Status.Values[2] = 90
	a.Modifiers = [8]int32{0: 40, 4: 100, 5: 90}
	saved := a.Modifiers
	d.Values[3], d.Modifiers[1], d.LastTarget = 60, 40, 8
	e.Fields[44], e.Fields[45], e.Fields[52], e.Fields[53] = 1, 50, 50, 1
	q.roll = func(lo, hi int) int {
		if hi == 10000 {
			return hi
		}
		return 100
	}
	out, ok := s.counterStrike(0, 10)
	if !ok || out.damage != 182 || out.cover != -2 || s.factor != 0.37 || s.secondary != 1.5 || a.Commands[0].Action != 2502 || a.Modifiers != saved || d.Modifiers[1] != 0 || d.LastTarget != 8 {
		t.Fatal(out, ok, s.factor, s.secondary, a.Modifiers)
	}
	q.roll = func(lo, hi int) int { return -1 }
	if _, ok := s.counterStrike(0, 10); ok || a.Modifiers != saved || a.Commands[0].Action != 2502 || d.LastTarget != 8 {
		t.Fatal(ok, a.Modifiers)
	}
}
