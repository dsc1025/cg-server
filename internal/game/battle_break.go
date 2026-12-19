package game

import (
	"fmt"
	"strings"
)

func (t battleTargets) equipmentSnapshot(a *BattleActor) bool {
	if a.ActionFlags&1 != 0 {
		return true
	}
	pos := t.positionOf(a.Number)
	if pos < 0 {
		return false
	}
	v, _ := a.view(t.data.Enemies)
	image, mount := v.Image, int32(0)
	if a.Mount != nil {
		v, _ = a.Mount.view(t.data.Enemies)
		mount = v.Image
	}
	heads := a.headEffects(t.data, t.notices.HeadMode)
	packet := fmt.Sprintf("CBC|%X|%X|%X|%X|%X|%X|%X|%X|", pos, uint32(image), uint32(v.HP), uint32(v.MaxHP), uint32(v.FP), uint32(v.MaxFP), uint32(mount), uint32(heads[0]))
	if t.notices.HeadMode == 2 {
		packet += fmt.Sprintf("%X|%X|%X|%X|%X|", uint32(heads[1]), t.data.Appearance.Gear[heads[1]], uint32(heads[0]), uint32(heads[2]), t.data.Appearance.Gear[heads[2]])
	}
	return t.Deferred.Append(packet)
}

func (t battleTargets) removeBroken(a *BattleActor, slot int) bool {
	item := a.battleItem(slot)
	if item == nil {
		return false
	}
	if item.Fields[4]&0x30 != 0 {
		item.Fields[71] = 0
		return true
	}
	if a.Spawn != nil {
		return a.releaseEnemyItem(slot)
	}
	owner := t.equipmentOwner(a)
	if owner == nil || owner.Player == nil || t.notices.EquipmentChange == nil {
		return false
	}
	petSlot := -1
	if a.Pet != nil {
		for i := 0; i < 5; i++ {
			if owner.Player.Pets[i] == a.Pet {
				petSlot = i
				break
			}
		}
		if petSlot < 0 {
			return false
		}
	}
	if !t.notices.EquipmentChange(owner.Number, petSlot, slot) {
		return false
	}
	if m := owner.Mount; m != nil && m.riding != nil && (a == m || a == owner) {
		saved := m.riding
		m.riding = nil
		if !t.BeginRiding(owner, t.data, saved.current[0], saved.current[1]) {
			m.riding = saved
			return false
		}
		m.riding.limit = saved.limit
	}
	if a.Player != nil {
		_, ok := t.modifiers(a, t.data)
		return ok
	}
	return true
}

type durabilityScan int

const (
	halfDurability durabilityScan = iota
	lowWeapon
	lowArmor
	brokenWeapon
	brokenEquipment
)

func (t battleTargets) scanEquipment(a *BattleActor, mode durabilityScan) bool {
	messages := t.notices.Messages
	var names []string
	slots := []int{0, 1, 2, 3, 4, 5, 6, 7}[:a.equipmentSlots()]
	suffix := int32(662)
	switch mode {
	case halfDurability:
		suffix = 741
	case lowWeapon:
		slots = []int{2, 3}
	case brokenWeapon:
		slots = []int{2, 3, 5, 6}
		suffix = 663
	case brokenEquipment:
		suffix = 663
	}
	for _, slot := range slots {
		item := a.battleItem(slot)
		if !durable(item) {
			continue
		}
		shield := item.Fields[3] == 7
		switch mode {
		case halfDurability:
			if !durabilityCrossed(item, 50) {
				continue
			}
		case lowWeapon:
			if shield || !durabilityCrossed(item, 10) {
				continue
			}
		case lowArmor:
			if item.Fields[3] <= 6 || !durabilityCrossed(item, 10) {
				continue
			}
		case brokenWeapon:
			if item.Fields[65] > 0 || slot < 4 && shield || slot >= 5 && item.Fields[3] != 55 {
				continue
			}
		case brokenEquipment:
			if item.Fields[65] > 0 {
				continue
			}
		}
		names = append(names, strings.Replace(messages[661], "%s", wearName(item), 1))
		if mode == brokenWeapon || mode == brokenEquipment {
			if mode == brokenEquipment && shield && a.Commands[0].Action == 43 {
				a.Commands[0].Action, a.Commands[0].Tech = 0, -1
			}
			if !t.removeBroken(a, slot) {
				return false
			}
		}
	}
	if len(names) == 0 {
		return true
	}
	v, _ := a.view(t.data.Enemies)
	header := strings.Replace(messages[660], "%s", v.Name[:min(32, len(v.Name))], 1)
	if !t.Deferred.Append("CHT|14|4|3|0|" + header + strings.Join(names, messages[659]) + messages[suffix]) {
		return false
	}
	return mode < brokenWeapon || t.equipmentSnapshot(a)
}

func (t battleTargets) equipmentAftermath(source, target int) bool {
	_, attacker := t.actorAt(source)
	e, a := t.actorAt(target)
	if attacker == nil || a == nil {
		return false
	}
	if t.equipmentExempt(attacker) && t.equipmentExempt(a) {
		return true
	}
	if e.Actor.Mount == a {
		for _, mode := range [...]durabilityScan{halfDurability, lowArmor, brokenEquipment} {
			if !t.scanEquipment(a, mode) {
				return false
			}
		}
		a = &e.Actor
	}
	for mode := halfDurability; mode <= brokenEquipment; mode++ {
		if !t.scanEquipment(a, mode) {
			return false
		}
	}
	return true
}
