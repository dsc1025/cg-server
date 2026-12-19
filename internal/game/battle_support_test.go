package game

import (
	"testing"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
)

func TestBattleModifierExpiry(t *testing.T) {
	for _, tc := range []struct {
		action int32
		field  int
		amount int32
	}{
		{36, 57, 20}, {67, 54, 20}, {68, 54, -20}, {69, 55, 20}, {70, 55, -20}, {71, 56, 20}, {72, 56, -20}, {83, 57, -20},
	} {
		q, l := skillAttackFixture(t, tc.action, "SR:100 AR:1 D1:10 D2:20")
		e := q.AtPosition(0)
		e.Actor.Commands[0].Target = 0
		if err := q.ExecuteTurn(123, q.data, ReadBattleRules(nil)); err != nil {
			t.Fatal(err)
		}
		if e.Fields[tc.field] != tc.amount || e.Fields[47] != 1 || e.Actor.ActionFlags&0x40000 == 0 || l.State.ForcePoint != 43 || string(q.Transcript) != "M|SKL|s64|f7|i49|l1E|pFFFFFFFF|0|a0|0|f80000|FF|" {
			t.Fatal(tc, e.Fields, e.Actor.ActionFlags, string(q.Transcript))
		}
		q.AdvanceRound()
		e.Actor.Commands[0] = resource.Command{Action: 1, Target: -1, Tech: -1}
		if err := q.ExecuteTurn(124, q.data, ReadBattleRules(nil)); err != nil {
			t.Fatal(err)
		}
		if e.Fields[tc.field] != 0 || e.Fields[47] != -1 || e.Actor.ActionFlags&0x40000 != 0 || string(q.Transcript) != "M|bg|0|PUE|0|" {
			t.Fatal(tc, e.Fields, e.Actor.ActionFlags, string(q.Transcript))
		}
	}
}

func TestBattleModifierEquipment(t *testing.T) {
	q, l := skillAttackFixture(t, 69, "SR:50 AR:3 D1:10")
	q.roll = func(lo, hi int) int { return 74 }
	e := q.AtPosition(10)
	item := &character.Item{Enabled: true, Fields: [79]int32{45: 13, 46: 2, 47: 50, 63: 1}}
	l.Items = []*character.Item{item}
	if !q.modifierSkill(0) || e.Fields[55] != 0 {
		t.Fatal(e.Fields)
	}
	item.Fields[65] = 1
	if !q.modifierSkill(0) || e.Fields[55] != 10 || e.Fields[47] != 3 {
		t.Fatal(e.Fields)
	}
	q.AtPosition(0).Actor.Commands[0].Action = 68
	if !q.modifierSkill(0) || e.Fields[54] != 0 || e.Fields[46] != 69 {
		t.Fatal(e.Fields)
	}
}

func TestBattleProtectionSkills(t *testing.T) {
	for i, field := range []int{60, 59, 61, 62, 63, 64} {
		q, l := skillAttackFixture(t, int32(51+i), "D1:2 D2:3 RS:20 RE:30 CH:2")
		e := q.AtPosition(10)
		param := int32(30)
		if i == 2 || i == 5 {
			param = 2
		}
		if !q.supportSkill(0) || e.Fields[field] != 3 || e.Fields[7] != param || l.State.ForcePoint != 43 || string(q.Output) != "SKL|s64|f7|i49|l1E|pFFFFFFFF|0|a0|A|f0|FF|" {
			t.Fatal(field, e.Fields, string(q.Output))
		}
		q.data.Skills.Techs[0].Text[2] = "D1:7"
		if !q.supportSkill(0) || e.Fields[field] != 3 {
			t.Fatal(e.Fields)
		}
		for j := 0; j < 3; j++ {
			if !q.tickProtection(10) {
				t.Fatal(j)
			}
		}
		if e.Fields[field] != 0 {
			t.Fatal(e.Fields)
		}
	}
}

func TestBattleRecoveryTurns(t *testing.T) {
	q, l := skillAttackFixture(t, 57, "RR:20 CH:2")
	e := q.AtPosition(0)
	e.Actor.Commands[0].Target = 0
	l.State.HP, l.Status.Values[6] = 60, 125
	if err := q.ExecuteTurn(123, q.data, ReadBattleRules(nil)); err != nil {
		t.Fatal(err)
	}
	if e.Fields[71] != 2 || e.Fields[5] != 20 || l.State.HP != 60 {
		t.Fatal(e.Fields, l.State.HP)
	}
	e.Actor.Commands[0] = resource.Command{Action: 1, Target: -1, Tech: -1}
	for i, hp := range []int32{85, 100, 100} {
		q.AdvanceRound()
		if err := q.ExecuteTurn(124+int32(i), q.data, ReadBattleRules(nil)); err != nil {
			t.Fatal(err)
		}
		want := "M|PSN|1|t0|a0|f0|d19|bg|0|"
		if i == 2 {
			want = "M|bg|0|"
		}
		if l.State.HP != hp || string(q.Transcript) != want {
			t.Fatal(i, l.State.HP, string(q.Transcript))
		}
	}
}
