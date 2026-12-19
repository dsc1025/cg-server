package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
	"testing"
)

func TestBattleWeaponGate(t *testing.T) {
	b, d, _ := orderFixture(t, func(lo, hi int) int { return lo })
	d.Skills.Skills = make([]resource.Skill, 1)
	d.Skills.Skills[0].Fields[7] = 1<<4 | 1<<7
	a := &b.Entry(1).Actor
	a.Commands[0] = resource.Command{Action: 2500, Target: 10, Tech: 100}
	a.Modifiers[4] = 8
	b.prepareWeapon(a, 4, d.Skills)
	if b.Animation != 3 || a.Commands[0].Action != 2500 {
		t.Fatal(a.Commands)
	}
	b.prepareWeapon(a, -1, d.Skills)
	if b.Animation != 3 || b.WeaponClass != -1 || a.Modifiers[4] != 8 {
		t.Fatal(a.Modifiers)
	}
	a.Commands[0].Action = 74
	b.prepareWeapon(a, 5, d.Skills)
	if b.Animation != 1 || a.Commands[0].Action != 74 {
		t.Fatal(a.Commands)
	}
	d.Skills.Techs[0].Fields[2] = 1003
	b.prepareWeapon(a, 6, d.Skills)
	if b.Animation != 2 || a.Commands[0] != (resource.Command{Action: 4, Target: 10, Tech: -1}) || a.Modifiers != [8]int32{} {
		t.Fatal(a.Commands, a.Modifiers)
	}
}

func TestBattleDamageContext(t *testing.T) {
	var calls [][2]int
	b, d, l := orderFixture(t, func(lo, hi int) int { calls = append(calls, [2]int{lo, hi}); return (lo + hi) / 2 })
	l.Status.Tribe = 6
	l.Status.Modifiers[3] = 7
	dst, ok := b.damageView(0, d.Enemies)
	if !ok || dst.defense != 80 || dst.effectiveTribe != 6 || dst.criticalRate() != 900 {
		t.Fatal(dst)
	}
	a := damageActor{BattleView: BattleView{Kind: 3}, attack: 120}
	calls = nil
	dst.typeState, dst.treatment = 1, 1
	rows := [][20]int32{{18: 100, 19: 5}}
	n, ok := b.physicalBase(a, dst, false, 0, ReadBattleRules(nil), rows)
	if !ok || n != 120 || len(calls) != 3 || calls[0] != [2]int{95, 105} || calls[1] != [2]int{90, 110} || calls[2] != calls[0] {
		t.Fatal(n, ok, calls)
	}
	x, y := [4]float32{100}, [4]float32{0, 100}
	if elementRate(x, y, 30, 0) != 30 || elementRate(x, y, 30, 50) != 7 || elementRate(y, x, 30, 40) != -30 || fieldDamage(y, 2, 30, 100) != 70 || fieldDamage(y, 1, 30, 100) != 100 {
		t.Fatal("element adjustment")
	}
}

func TestBattleEquipmentTribe(t *testing.T) {
	b, d, l := orderFixture(t, func(lo, hi int) int { return lo })
	d.Enemies = &resource.Enemies{Bases: make([]resource.EnemyBase, 2)}
	for i := range d.Enemies.Bases {
		d.Enemies.Bases[i].Fields[0] = 500
	}
	d.Enemies.Bases[1].Fields[3] = 6
	item := func(kind int32) *character.Item { return &character.Item{Fields: [79]int32{3: kind, 63: 1, 77: 500}} }
	l.Items = []*character.Item{item(8), nil, item(1), item(7)}
	a, _ := b.damageView(0, d.Enemies)
	dst := damageActor{BattleView: BattleView{Kind: 1}, effectiveTribe: 0}
	if n := strikeTribeRate(a, dst, l, d); n != -10 {
		t.Fatal(n)
	}
	dst.Kind = 2
	if n := strikeTribeRate(a, dst, l, d); n != -20 {
		t.Fatal(n)
	}
}
