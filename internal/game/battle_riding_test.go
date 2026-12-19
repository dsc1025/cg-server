package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"testing"
)

func TestBattleRidingHitAndDetach(t *testing.T) {
	q, _ := targetFixture(t)
	r := &q.AtPosition(0).Actor
	l := r.Player
	l.Status.Modifiers[3] = 7
	p := &character.Pet{}
	p.Fields[0], p.Fields[9], p.Fields[10] = 3, 60, 20
	p.BeforeInjury.Values = [7]int32{80, 30, 30, 25, 20, 105, 95}
	p.Status = p.BeforeInjury
	p.Skills[0], p.Skills[2] = 40332, 40330
	q.data.Skills.TechIndex[40330], q.data.Skills.TechIndex[40332] = 0, 1
	q.data.Skills.Techs[0].Text[2] = "DD:10"
	q.data.Skills.Techs[1].Text[2] = "DD:25"
	r.Mount = &BattleActor{Number: 3, Owner: 1, Pet: p}
	if !q.BeginRiding(r, q.data, 60, 20) || p.Fields[9] != 160 || p.Fields[10] != 70 || p.Status.Values != [7]int32{180, 80, 55, 45, 70, 105, 95} || p.Status.Modifiers[3] != 3 {
		t.Fatal(p.Fields[9:11], p.Status)
	}
	h, ok := q.physicalHit(10, 0, 21, 0, 0)
	if !ok || h.amount != 21 || p.Fields[9] != 139 || l.State.HP != 89 || r.Mount.riding.current[0] != 50 || p.Fields[35] != 1 {
		t.Fatal(h, ok, p.Fields[9], l.State.HP, r.Mount.riding)
	}
	p.Fields[10] = 61
	r.splitRidingResource(1)
	l.Pets = map[int]*character.Pet{2: p}
	pool, _ := NewSlots[BattleRuntime](0, 1)
	hnd, _ := pool.Acquire(*q.BattleRuntime)
	saved := RidingSnapshot(hnd, l)
	if saved == l || saved.Pets[2] == p || saved.Pets[2].Fields[9] != 50 || saved.Pets[2].Fields[10] != 16 || p.Fields[9] != 139 || p.Fields[10] != 61 {
		t.Fatal("mounted snapshot")
	}
	pool.Release(hnd)
	if RidingSnapshot(hnd, l) != l {
		t.Fatal("expired battle")
	}
	if l.State.ForcePoint != 45 || r.Mount.riding.current[1] != 16 {
		t.Fatal(l.State.ForcePoint, r.Mount.riding)
	}
	if !q.DetachPlayer(r.Number) || p.Fields[9] != 50 || p.Fields[10] != 16 || p.Status.Values != p.BeforeInjury.Values || l.State.HP != 89 || l.State.ForcePoint != 45 {
		t.Fatal(p.Fields[9:11], p.Status.Values, l.State.HP, l.State.ForcePoint)
	}
}

func TestBattleRidingLethalHit(t *testing.T) {
	q, _ := targetFixture(t)
	r := &q.AtPosition(0).Actor
	p := &character.Pet{}
	p.Fields[0] = 3
	p.BeforeInjury.Values[0] = 40
	r.Mount = &BattleActor{Number: 3, Owner: 1, Pet: p}
	if !q.BeginRiding(r, q.data, 20, 0) {
		t.Fatal("mount")
	}
	if _, ok := q.physicalHit(10, 0, 119, 0, 0); !ok || r.Player.State.HP != 1 || r.Mount.riding.current[0] != 0 {
		t.Fatal(r.Player.State.HP, r.Mount.riding)
	}
	if _, ok := q.physicalHit(10, 0, 1, 0, 0); !ok || r.Player.State.HP != 0 || p.Fields[9] != 0 {
		t.Fatal(r.Player.State.HP, p.Fields[9])
	}
	r.EndRidingBattle()
	if r.Player.State.HP != 1 || p.Fields[9] != 1 || r.Mount.riding != nil {
		t.Fatal(r.Player.State.HP, p.Fields[9])
	}
}
