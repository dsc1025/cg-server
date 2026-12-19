package game

import (
	"testing"

	"github.com/dsc1025/cg-server/internal/resource"
)

func TestMagicAttackDamage(t *testing.T) {
	q, l := skillAttackFixture(t, 46, "AR:1000")
	q.data.Skills.Techs[0].Fields[3] = 1
	q.data.Skills.Techs[0].Fields[2] = 0
	e, d := q.AtPosition(0), q.AtPosition(10)
	l.Status.Values[5], d.Actor.Values[5] = 123, 123
	q.roll = func(lo, hi int) int {
		if lo == 95 && hi == 105 {
			return 100
		}
		if lo == 0 && hi == 9999 {
			return 0
		}
		return hi
	}
	rules := ReadBattleRules(nil)
	check := func(want int32, crit bool) {
		t.Helper()
		got, ok := q.magicAttackDamage(0, 10, 1000, 1, rules)
		if !ok || got.amount != want || got.critical != crit {
			t.Fatal(got, ok, want)
		}
	}
	check(672, false)
	d.Actor.Commands[0].Action = 44
	d.Fields[67] = 1
	l.Status.Modifiers[3] = 10
	rules.Magic.critical = true
	check(210, true)
	e.Fields[53], e.Fields[52] = 1, -50
	check(105, true)
	if q.HitCounts[10] != 3 {
		t.Fatal(q.HitCounts)
	}
}

func TestMagicResistance(t *testing.T) {
	q, l := skillAttackFixture(t, 46, "")
	q.data.Skills.Techs[0].Fields[2] = 0
	enemy := &q.AtPosition(10).Actor
	enemy.Commands[0] = resource.Command{Action: 46, Tech: 100}
	l.Status.Values[5], enemy.Values[5] = 123, 123
	l.Status.Modifiers[17] = 1
	q.data.RSS = resource.RSS{19: {1: 25, 16: 1, 31: 1}}
	q.roll = func(lo, hi int) int {
		if lo != 95 || hi != 105 {
			t.Fatal(lo, hi)
		}
		return 100
	}
	got, ok := q.magicAttackDamage(10, 0, 1000, 1, ReadBattleRules(nil))
	if !ok || got.amount != 570 {
		t.Fatal(got, ok)
	}
}

func TestMagicMissileDamage(t *testing.T) {
	q, l := skillAttackFixture(t, 2509, "AR:90 MND:120 MR:7")
	l.Status.Values[5] = 120
	rules := ReadBattleRules(nil)
	for _, tc := range []struct {
		count  int
		amount int32
	}{{1, 97}, {2, 86}, {10, 1}} {
		got, ok := q.missileDamage(0, 10, tc.count, rules)
		if !ok || got.amount != tc.amount {
			t.Fatal(tc, got, ok)
		}
	}
	l.Status.Modifiers[3] = 1
	rules.Magic.critical = true
	got, ok := q.missileDamage(0, 10, 2, rules)
	if !ok || !got.critical || got.amount != 107 {
		t.Fatal(got, ok)
	}
}
