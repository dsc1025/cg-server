package game

import "testing"

func TestPhysicalHitProtection(t *testing.T) {
	q, _ := targetFixture(t)
	a := &q.AtPosition(0).Actor
	d := q.AtPosition(10)
	a.Commands[0].Action = 4
	d.Actor.Commands[0].Action = 4
	d.Fields[7], d.Fields[60], d.Fields[63] = 50, 1, 2
	h, ok := q.physicalHit(0, 10, 20, 0, 0)
	if !ok || h.flags != 0x2000 || h.victim != 0 || h.amount != 20 || a.Player.State.HP != 80 || a.Player.State.DamageCount != 1 || d.Fields[63] != 0 || d.Fields[7] != 0 {
		t.Fatal(h, ok)
	}
	d.Fields[7], d.Fields[59] = 50, 1
	h, ok = q.physicalHit(0, 10, 20, 0, 0)
	if !ok || h.flags != 0x4000 || h.amount != 30 || d.Actor.Enemy.HP != 80 || d.Fields[59] != 0 {
		t.Fatal(h, ok)
	}
	d.Fields[7], d.Fields[61] = 2, 3
	for i := int32(1); i >= 0; i-- {
		h, ok = q.physicalHit(0, 10, 50, 0, 0)
		if !ok || h.flags != 0x8000 || d.Fields[7] != i || d.Fields[61] != i*3 || d.Actor.Enemy.HP != 80 {
			t.Fatal(h, ok, i)
		}
	}
	d.Actor.TypeState = 2
	h, ok = q.physicalHit(0, 10, 50, -1, 2)
	if !ok || h.flags != 0x10000000 || h.amount != 0 || d.Actor.Enemy.HP != 80 || d.Actor.damageCount != 4 {
		t.Fatal(h, ok)
	}
}

func TestPhysicalHitBarrierGuardAndOverkill(t *testing.T) {
	q, draws := targetFixture(t)
	d := &q.AtPosition(10).Actor
	d.Commands[0].Action, d.Commands[0].Tech = 43, 100
	q.data.Skills.Techs[0].Text[2] = "RS:30 RE:50 AR:1"
	q.barriers[1] = battleBarrier{tech: 100, duration: 1}
	h, ok := q.physicalHit(0, 10, 100, 0, 0)
	if !ok || h.flags != 0x20000000 || d.damageCount != 0 || len(*draws) != 0 {
		t.Fatal(h, ok)
	}
	q.barriers[1].duration = 0
	h, ok = q.physicalHit(0, 10, 100, 0, 0)
	if !ok || h.flags != 0x400 || h.amount != 70 || d.Enemy.HP != 0 || d.overkill != 20 || q.barriers[1].tech != 0 || len(*draws) != 1 || (*draws)[0] != [2]int{30, 50} {
		t.Fatal(h, ok, d.overkill)
	}
	h, ok = q.physicalHit(0, 10, 120, -1, 2)
	if !ok || h.severity != 1 || d.overkill != 0 || len(*draws) != 1 {
		t.Fatal(h, ok)
	}
	d.Enemy.Kind = 70
	h, ok = q.physicalHit(0, 10, 141, -1, 2)
	if !ok || h.severity != 2 || h.amount != 140 || d.Enemy.HP != 1 {
		t.Fatal(h, ok)
	}
}

func TestCombinationHitSettlement(t *testing.T) {
	q, _ := targetFixture(t, 1)
	d := q.AtPosition(10)
	d.Actor.Commands[0].Action = 4
	var state combinationDamage
	rate := ReadBattleRules(nil).ComboRate
	h, ok := q.combinationHit(0, 10, 10, 2, rate, false, &state)
	if !ok || h.amount != 12 || state.total != 12 || d.Actor.Enemy.HP != 50 || !h.wear {
		t.Fatal(h, state)
	}
	h, ok = q.combinationHit(11, 10, 20, 2, rate, true, &state)
	if !ok || h.amount != 24 || state.total != 36 || d.Actor.Enemy.HP != 14 || d.Actor.damageCount != 1 {
		t.Fatal(h, state)
	}
	state = combinationDamage{}
	d.Fields[60] = 1
	h, ok = q.combinationHit(0, 10, 15, 2, rate, false, &state)
	if !ok || h.effect != 0x2000 || h.source != 10 || h.victim != 0 || state.total != 0 || q.AtPosition(0).Actor.Player.State.HP != 85 {
		t.Fatal(h, state)
	}
	d.Fields[61] = 1
	h, ok = q.combinationHit(11, 10, 15, 2, rate, true, &state)
	if !ok || h.wear || h.effect != 0x8000 || state.total != 1 || d.Actor.Enemy.HP != 13 {
		t.Fatal(h, state)
	}
}
