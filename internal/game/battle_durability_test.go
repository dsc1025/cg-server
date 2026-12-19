package game

import (
	"testing"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
)

func durabilityFixture(t *testing.T) (battleTargets, *character.Login) {
	t.Helper()
	q, _ := targetFixture(t)
	l := q.AtPosition(0).Actor.Player
	l.State.Name = "actor"
	l.Items = make([]*character.Item, 12)
	q.notices.Messages = resource.Messages{355: "%s saved %s with %s|", 660: "%s:", 661: "[%s]", 659: ",", 741: "half|", 662: "low|", 663: "broken|"}
	q.roll = func(lo, hi int) int {
		if hi == 99999 {
			return 10101
		}
		return physicalRoll(lo, hi)
	}
	q.notices.EquipmentChange = func(owner, pet, slot int) bool {
		if owner != 1 || pet != -1 {
			t.Fatal(owner, pet, slot)
		}
		if slot >= 8 && l.Items[slot].Fields[9] > 1 {
			l.Items[slot].Fields[9]--
		} else {
			l.Items[slot] = nil
		}
		return true
	}
	return q, l
}

func testDurableItem(name string, kind, current int32) *character.Item {
	return &character.Item{Enabled: true, Fields: [79]int32{3: kind, 13: 100, 65: current}, Text: [13]string{name}}
}

func TestPhysicalDurabilityThresholds(t *testing.T) {
	q, l := durabilityFixture(t)
	l.Items[0] = testDurableItem("hat", 8, 51)
	l.Items[2] = testDurableItem("sword", 1, 11)
	l.Items[3] = testDurableItem("shield", 7, 11)
	flags, ok := q.restoreDurability(10, 0)
	if !ok || flags != 0x5400000 || !q.equipmentAftermath(10, 0) {
		t.Fatal(ok, flags)
	}
	if string(q.Deferred) != "CHT|14|4|3|0|actor:[hat]half|CHT|14|4|3|0|actor:[sword]low|CHT|14|4|3|0|actor:[shield]low|" {
		t.Fatal(string(q.Deferred))
	}
	q.Deferred = nil
	if flags, ok = q.restoreDurability(10, 0); !ok || flags != 0 || !q.equipmentAftermath(10, 0) || len(q.Deferred) != 0 {
		t.Fatal(flags, ok, string(q.Deferred))
	}
}

func TestPhysicalDurabilityProtection(t *testing.T) {
	q, l := durabilityFixture(t)
	sword := testDurableItem("sword", 1, 1)
	l.Items[2] = sword
	l.Items[8] = &character.Item{Fields: [79]int32{9: 2, 45: 17, 63: 1}, Text: [13]string{1: "charm"}}
	for i := 0; i < 2; i++ {
		q.Deferred = nil
		flags, ok := q.restoreDurability(10, 0)
		if !ok || flags != 0x2000000 || !q.equipmentAftermath(10, 0) || sword.Fields[65] != 1 || string(q.Deferred) != "CHT|14|4|3|0|actor saved sword with charm|" {
			t.Fatal(flags, ok, sword.Fields[65], string(q.Deferred))
		}
		if i == 0 && l.Items[8].Fields[9] != 1 || i == 1 && l.Items[8] != nil {
			t.Fatal("consumption", i)
		}
	}
	q.Deferred = nil
	flags, ok := q.restoreDurability(10, 0)
	if !ok || flags != 0x2800000 || !q.equipmentAftermath(10, 0) || l.Items[2] != nil || string(q.Deferred) != "CHT|14|4|3|0|actor:[sword]broken|CBC|0|0|64|64|32|32|0|FFFFFFFF|" {
		t.Fatal(flags, ok, string(q.Deferred))
	}
}

func TestPhysicalDurabilityRetainShield(t *testing.T) {
	q, l := durabilityFixture(t)
	a := &q.AtPosition(0).Actor
	a.Commands[0].Action = 43
	shield := testDurableItem("shield", 7, 1)
	shield.Fields[4] = 0x20
	l.Items[3] = shield
	l.Items[8] = &character.Item{Fields: [79]int32{9: 1, 45: 17, 63: 1}}
	flags, ok := q.restoreDurability(10, 0)
	if !ok || flags != 0x4000000 || !q.equipmentAftermath(10, 0) || l.Items[3] != shield || shield.Fields[71] != 0 || shield.Fields[65] != 0 || l.Items[8] == nil || a.Commands[0].Action != 0 {
		t.Fatal(flags, ok, shield.Fields[71], a.Commands[0])
	}
}

func TestPhysicalWeaponBreakStopsAttack(t *testing.T) {
	q, l := durabilityFixture(t)
	l.Items[2] = testDurableItem("sword", 1, 1)
	a := &q.AtPosition(10).Actor
	a.Commands[0] = resource.Command{Action: 4, Tech: -1, Target: 0}
	a.Values[2] = 30
	q.AtPosition(0).Actor.Commands[0].Action = 4
	s := strikeContext{battleTargets: q, rules: ReadBattleRules(nil), factor: 1, secondary: 1}
	code, ok := s.attackOnce(10, 0, 0, false)
	if !ok || code != 3 || l.Items[2] != nil || string(q.Output) != "aA|d0|2800001|7|" {
		t.Fatal(code, ok, string(q.Output))
	}
}
