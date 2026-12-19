package game

import (
	"testing"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
)

func physicalRoll(lo, hi int) int {
	if lo == 90 && hi == 110 {
		return 100
	}
	return hi
}

func TestBattleCombinedTurn(t *testing.T) {
	b, d, l := orderFixture(t, func(lo, hi int) int {
		if lo == 1 && hi == 100 {
			return 1
		}
		return physicalRoll(lo, hi)
	})
	l.Status.Values[2] = 30
	second := *l
	second.Status.Values[4] = 190
	if _, code := b.Insert(0, 1, BattleActor{Number: 3, Player: &second}); code != 0 {
		t.Fatal(code)
	}
	for _, id := range []int{1, 3} {
		a := &b.Entry(id).Actor
		a.State = 3
		a.Commands[0] = resource.Command{Action: 4, Target: 10, Tech: -1}
	}
	enemy := &b.Entry(2).Actor
	enemy.Commands[0].Action = 0
	enemy.Values[3] = 80
	helper := b.Entry(3)
	helper.applyModifier(&helper.Actor, 36, 10, 1, false)
	if err := b.ExecuteTurn(123, d, ReadBattleRules(nil)); err != nil {
		t.Fatal(err)
	}
	if string(b.Transcript) != "M|CMB|dA|a0|f1|dD|a1|f1|dD|FF|PUE|1|" || enemy.Enemy.HP != 24 || enemy.damageCount != 1 || helper.Fields[57] != 0 {
		t.Fatal(string(b.Transcript), enemy.Enemy, enemy.damageCount, b.Order)
	}
}

func TestBattleNormalTurn(t *testing.T) {
	b, d, l := orderFixture(t, physicalRoll)
	l.Status.Values[2] = 90
	a := &b.AtPosition(0).Actor
	a.Commands[0] = resource.Command{Action: 4, Target: 10, Tech: -1}
	enemy := &b.AtPosition(10).Actor
	enemy.Values[3] = 60
	enemy.Enemy.HP = 100
	enemy.Commands[0].Action = 0
	var received string
	b.notices.Deliver = func(n int, packet string) {
		if n == 1 {
			received = packet
		}
	}
	if err := b.ExecuteTurn(123, d, ReadBattleRules(nil)); err != nil {
		t.Fatal(err)
	}
	if enemy.Enemy.HP != 0 || enemy.Flags&1 == 0 || enemy.damageCount != 1 || received != "M|SKL|s1C84|f0|i49|l1E|pFFFFFFFF|a0|a0|dA|21|6C|FF|END|" {
		t.Fatal(received, enemy.Enemy, enemy.Flags, enemy.damageCount)
	}
}

func TestBattleNormalMultiHit(t *testing.T) {
	q, _ := targetFixture(t)
	a := &q.AtPosition(0).Actor
	a.Commands[0] = resource.Command{Action: 4, Target: 10, Tech: -1}
	a.Player.Status.Values[2] = 90
	a.Player.Items = make([]*character.Item, 4)
	bow := &character.Item{Enabled: true}
	bow.Fields[3], bow.Fields[14], bow.Fields[15] = 4, 2, 2
	a.Player.Items[2] = bow
	q.prepareWeapon(a, 4, q.data.Skills)
	enemy := &q.AtPosition(10).Actor
	enemy.Values[3] = 60
	enemy.Enemy.HP = 100
	q.roll = physicalRoll
	if !q.normalAttack(0, ReadBattleRules(nil)) || enemy.damageCount != 2 || enemy.Enemy.HP != 38 || q.HitCounts[10] != 2 || string(q.Output) != "SKL|s1C84|f0|i49|l1E|pFFFFFFFF|w3|a0|dA|5|1F|dA|5|1F|FF|" {
		t.Fatal(string(q.Output), enemy.Enemy, enemy.damageCount, q.HitCounts)
	}
}

func TestBattleNormalCounterChain(t *testing.T) {
	q, l := durabilityFixture(t)
	hat := testDurableItem("hat", 8, 51)
	l.Items[0] = hat
	a := &q.AtPosition(0).Actor
	a.Commands[0] = resource.Command{Action: 4, Target: 10, Tech: -1}
	a.Player.Status.Values[2] = 30
	a.Player.Status.Modifiers[4] = 100
	enemy := &q.AtPosition(10).Actor
	enemy.Values[2], enemy.Values[3] = 30, 80
	enemy.Enemy.HP = 100
	enemy.Commands[0].Action = 4
	enemy.Counter = 100
	q.selection = func() uint32 { return 1 }
	rules := ReadBattleRules(nil)
	rules.MaxCounter = 2
	// The native float32 products 10 * .01 * 120 and 10 * .01 * 80 truncate to 11 and 7.
	if !q.normalAttack(0, rules) || a.Player.State.HP != 95 || enemy.Enemy.HP != 81 || string(q.Output) != "SKL|s1C84|f0|i49|l1E|pFFFFFFFF|a0|a0|dA|1|B|aA|d0|f4000011|5|a0|dA|f11|8|FF|" {
		t.Fatal(string(q.Output), enemy.Enemy, a.Player.State.HP)
	}
	if hat.Fields[71] != 51 || hat.Fields[65] != 50 || string(q.Deferred) != "CHT|14|4|3|0|actor:[hat]half|" {
		t.Fatal(hat.Fields, string(q.Deferred))
	}
}

func TestBattleNormalRetargetAfterKill(t *testing.T) {
	q, _ := targetFixture(t, 1)
	a := &q.AtPosition(0).Actor
	a.Commands[0] = resource.Command{Action: 4, Target: 10, Tech: -1}
	a.Player.Status.Values[2] = 90
	a.Player.Items = []*character.Item{nil, nil, {Enabled: true, Fields: [79]int32{3: 4, 14: 2, 15: 2}}}
	q.prepareWeapon(a, 4, q.data.Skills)
	for _, pos := range []int{10, 11} {
		enemy := &q.AtPosition(pos).Actor
		enemy.Values[3] = 60
		enemy.Commands[0].Action = 0
	}
	q.roll = physicalRoll
	if !q.normalAttack(0, ReadBattleRules(nil)) || q.AtPosition(10).Actor.Enemy.HP != 0 || q.AtPosition(11).Actor.Enemy.HP != 38 || *q.Target(1) != 11 || q.HitCounts[10] != 1 || q.HitCounts[11] != 1 {
		t.Fatal(string(q.Output), q.HitCounts)
	}
}

func TestBattleNormalRangedReflection(t *testing.T) {
	q, _ := targetFixture(t)
	a := &q.AtPosition(0).Actor
	a.Commands[0] = resource.Command{Action: 4, Target: 10, Tech: -1}
	bow := &character.Item{Enabled: true, Fields: [79]int32{3: 4, 14: 1, 15: 1, 65: 50}}
	a.Player.Items = []*character.Item{nil, nil, bow}
	q.prepareWeapon(a, 4, q.data.Skills)
	q.AtPosition(10).Fields[60] = 1
	q.roll = func(lo, hi int) int {
		if hi == 99999 {
			t.Fatal("unexpected wear")
		}
		return physicalRoll(lo, hi)
	}
	if !q.normalAttack(0, ReadBattleRules(nil)) || q.AtPosition(10).Actor.Enemy.HP != 50 || a.Player.State.HP != 100 || bow.Fields[71] != 0 || q.AtPosition(10).Fields[60] != 0 {
		t.Fatal(string(q.Output), a.Player.State.HP, bow.Fields[71])
	}
}
