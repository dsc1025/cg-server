package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"testing"
)

func TestBattleEscapeThreshold(t *testing.T) {
	b, a, d := submitFixture(t)
	a.Player.State.Level = 20
	b.Entry(2).Actor.Enemy.Level = 20
	calls := 0
	b.roll = func(lo, hi int) int {
		if lo != 1 || hi != 99 {
			t.Fatal(lo, hi)
		}
		calls++
		return 36
	}
	if !b.escape(0, d) || a.State == 6 || string(b.Output) != "ESC|e0|f0|" {
		t.Fatal(string(b.Output))
	}
	if !b.escape(0, d) || a.State != 6 || calls != 2 || b.Entry(1).Fields[2] != 2 {
		t.Fatal(a.State, calls)
	}
	b, a, d = submitFixture(t)
	b.Entry(2).Actor.Enemy.Level = 99
	a.Player.Skills = []character.Skill{{ID: 1008, Techs: []int32{100}}}
	d.Skills.Techs[0].Fields[2] = 1008
	d.Skills.Techs[0].Text[2] = "SR:90"
	b.roll = func(lo, hi int) int {
		if lo == 1 {
			return 99
		}
		return 89
	}
	if !b.escape(0, d) || string(b.Output) != "ESC|e0|f2|" {
		t.Fatal(string(b.Output))
	}
}

func TestBattleEscapeStopsSecondary(t *testing.T) {
	b, a, d := submitFixture(t)
	a.Player.Items[8] = &character.Item{Fields: [79]int32{9: 2, 45: 16, 63: 1}}
	used := 0
	b.notices.EscapeItem = func(n, slot int) bool { used++; return n == 1 && slot == 8 }
	b.Submit(1, BattleInput{Command: "E"}, d)
	b.Submit(1, BattleInput{Command: "G"}, d)
	rules := ReadBattleRules(nil)
	rules.NormalChance = 0
	if err := b.ExecuteTurn(120, d, rules); err != nil || used != 1 || string(b.Transcript) != "M|ESC|e0|f1|END|" {
		t.Fatal(err, used, string(b.Transcript))
	}
	before := a.Commands
	if b.Submit(1, BattleInput{Command: "P"}, d).Notify || a.Commands != before || b.ExecuteTurn(121, d, rules) == nil || used != 1 {
		t.Fatal("late input")
	}
}
