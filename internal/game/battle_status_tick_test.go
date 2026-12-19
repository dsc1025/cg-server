package game

import (
	"testing"

	"github.com/dsc1025/cg-server/internal/character"
)

func TestBattleStatusTurn(t *testing.T) {
	for _, tc := range []struct {
		field  int
		report string
	}{
		{65, "PSN|0|1|a0|d0|f1C|ANR|a0|0|0|bg|0|"},
		{66, "ANR|a0|0|0|"},
		{67, "ANR|a0|0|0|"},
		{68, "PSN|2|1|a0|f0|d2|ANR|a0|0|0|bg|0|"},
		{70, "ANR|a0|0|0|bg|0|"},
	} {
		q, _ := targetFixture(t)
		q.roll = func(lo, hi int) int {
			if lo == 9 && hi == 11 {
				return 10
			}
			return hi
		}
		q.AtPosition(10).Actor.Commands[0].Action = 0
		e := q.AtPosition(0)
		e.Fields[tc.field], e.Fields[6] = 1, 1
		e.Actor.Player.Status.Attributes = [5]int32{2000, 2000, 2000, 2000, 2000}
		if err := q.ExecuteTurn(123, q.data, ReadBattleRules(nil)); err != nil {
			t.Fatal(err)
		}
		if string(q.Transcript) != "M|"+tc.report || e.Fields[tc.field] != 0 {
			t.Fatal(tc, string(q.Transcript), e.Fields)
		}
	}
}

func TestBattleStatusPriority(t *testing.T) {
	q, _ := targetFixture(t)
	e := q.AtPosition(0)
	e.Actor.Player.State.HP = 2
	e.Fields[65], e.Fields[66], e.Fields[68], e.Fields[69] = 1, 1, 1, 1
	for i, expected := range []bool{true, false, true, true} {
		ready, ok := q.tickStatus(0, ReadBattleRules(nil))
		if !ok || ready != expected {
			t.Fatal(i, ready, ok)
		}
	}
	if e.Actor.Player.State.HP != 1 || e.Actor.Player.State.ForcePoint != 48 || e.Fields[69] != 0 {
		t.Fatal(e.Fields)
	}
	e.Fields[65], e.Actor.TypeState = 1, 2
	q.Output = nil
	if _, ok := q.tickStatus(0, ReadBattleRules(nil)); !ok || string(q.Output) != "PSN|0|1|a0|d10000000|f0|ANR|a0|0|0|" {
		t.Fatal(string(q.Output))
	}
}

func TestBattleRidingPoison(t *testing.T) {
	q, _ := targetFixture(t)
	r := &q.AtPosition(0).Actor
	r.Player.State.HP = 5
	r.Player.Status.Attributes[0] = 20000
	p := &character.Pet{}
	p.Fields[0], p.Fields[9] = 3, 2
	p.BeforeInjury.Values[0] = 30
	p.Status = p.BeforeInjury
	r.Mount = &BattleActor{Number: 3, Owner: 1, Pet: p}
	if !q.BeginRiding(r, q.data, 2, 0) {
		t.Fatal("mount")
	}
	q.effectsEntry(0).Fields[65] = 1
	if _, ok := q.tickStatus(0, ReadBattleRules(nil)); !ok || p.Fields[9] != 2 || r.Player.State.HP != 1 || r.Mount.riding.current[0] != 1 || string(q.Output) != "PSN|0|1|a0|d0|f5|ANR|a0|0|0|" {
		t.Fatal(p.Fields[9], r.Player.State.HP, r.Mount.riding, string(q.Output))
	}
}
