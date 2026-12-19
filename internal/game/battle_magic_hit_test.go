package game

import (
	"testing"

	"github.com/dsc1025/cg-server/internal/character"
)

func TestMagicProtection(t *testing.T) {
	for _, tc := range []struct {
		field              int
		missile, combined  bool
		flags, hp, enemyHP int32
	}{
		{63, false, false, 0x10000, 40, 50},
		{63, false, true, 0x10000, 100, 50},
		{62, false, false, 0x20000, 100, 100},
		{60, true, false, 0x2000, 100, 50},
		{59, true, false, 0x4000, 100, 100},
		{60, false, false, 0, 100, 10},
	} {
		q, l := skillAttackFixture(t, 46, "")
		e := q.AtPosition(10)
		e.Actor.Enemy.HP, e.Actor.Enemy.MaxHP = 50, 100
		e.Fields[tc.field], e.Fields[7] = 1, 50
		h, ok := q.magicHit(0, 10, 40, tc.missile, tc.combined)
		if !ok || h.flags != tc.flags || l.State.HP != tc.hp || e.Actor.Enemy.HP != tc.enemyHP {
			t.Fatal(tc, h, l.State.HP, e.Actor.Enemy.HP)
		}
		if tc.flags != 0 && (e.Fields[7] != 0 || e.Fields[tc.field] != 0 || h.amount != 60) {
			t.Fatal(tc, h, e.Fields)
		}
	}
}

func TestMagicDummyDoll(t *testing.T) {
	q, l := durabilityFixture(t)
	l.Items[8] = &character.Item{Fields: [79]int32{9: 1, 45: 15, 46: 1, 63: 1}}
	l.Items[9] = &character.Item{Fields: [79]int32{9: 1, 45: 15, 46: 2, 63: 1}}
	e := q.AtPosition(0)
	e.Actor.Commands[0].Action = 0
	if h, ok := q.magicHit(10, 0, 1, false, false); !ok || h.flags != 0 || l.State.HP != 99 || l.Items[9] == nil {
		t.Fatal(h, l.State.HP)
	}
	e.Fields[64], e.Fields[7] = 1, 2
	for i := 0; i < 3; i++ {
		h, ok := q.magicHit(10, 0, 99, false, false)
		if !ok || h.flags != 0x40000 || l.State.HP != 99 || l.Items[8] == nil || (l.Items[9] == nil) != (i == 2) {
			t.Fatal(i, h, l.State.HP, l.Items)
		}
	}
	if h, ok := q.magicHit(10, 0, 99, false, false); !ok || h.flags != 0 || l.State.HP != 0 {
		t.Fatal(h, l.State.HP)
	}
}

func TestMagicDrain(t *testing.T) {
	q, l := skillAttackFixture(t, 47, "")
	l.State.HP = 60
	e := q.AtPosition(10)
	if h, ok := q.magicHit(0, 10, 41, false, false); !ok || h.amount != 41 || l.State.HP != 80 || e.Actor.Enemy.HP != 459 {
		t.Fatal(h, l.State.HP)
	}
	e.Fields[63] = 1
	if h, ok := q.magicHit(0, 10, 41, false, false); !ok || h.flags != 0x10000 || l.State.HP != 59 || e.Actor.Enemy.HP != 459 {
		t.Fatal(h, l.State.HP)
	}
}
