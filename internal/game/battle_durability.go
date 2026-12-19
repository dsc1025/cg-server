package game

import (
	"strings"

	"github.com/dsc1025/cg-server/internal/character"
)

func durable(item *character.Item) bool {
	return item != nil && item.Enabled && (item.Fields[4]&0x30 == 0 || item.Fields[65] > 0 || item.Fields[71] > 0)
}

func durabilityCrossed(item *character.Item, rate int32) bool {
	threshold := max(1, damageInt(float64(rate)*0.01*float64(item.Fields[13])))
	return item.Fields[65] <= threshold && threshold < item.Fields[71]
}

func (a *BattleActor) equipmentSlots() int {
	if a.Player != nil {
		return 8
	}
	return 5
}

func (a *BattleActor) durabilityFlags() uint32 {
	var half, weapon, armor, brokenWeapon, brokenArmor uint32
	for slot := 0; slot < a.equipmentSlots(); slot++ {
		item := a.battleItem(slot)
		if !durable(item) {
			continue
		}
		kind := item.Fields[3]
		if durabilityCrossed(item, 50) {
			half = 0x4000000
		}
		if kind > 6 {
			if durabilityCrossed(item, 10) {
				armor = 0x1000000
			}
			if item.Fields[65] < 1 {
				brokenArmor = 0x2000000
			}
		}
	}
	if a.Pet == nil {
		for _, slot := range [...]int{2, 3, 5, 6} {
			item := a.battleItem(slot)
			if !durable(item) {
				continue
			}
			if slot < 4 {
				if item.Fields[3] == 7 {
					continue
				}
				if durabilityCrossed(item, 10) {
					weapon = 0x400000
				}
			} else if item.Fields[3] != 55 {
				continue
			}
			if item.Fields[65] < 1 {
				brokenWeapon = 0x800000
			}
		}
	}
	return half + weapon + armor + brokenWeapon + brokenArmor
}

func (b *BattleRuntime) equipmentOwner(a *BattleActor) *BattleActor {
	if a.Pet != nil {
		if e := b.Entry(a.Owner); e != nil {
			return &e.Actor
		}
		return nil
	}
	return a
}

func (b *BattleRuntime) equipmentExempt(a *BattleActor) bool {
	owner := b.equipmentOwner(a)
	var floor int32
	if owner != nil && owner.Player != nil {
		floor = owner.Player.State.Floor
	}
	return b.notices.WearFloors.Exempt(int(floor))
}

func (a *BattleActor) releaseEnemyItem(slot int) bool {
	h := a.Spawn.Items[slot]
	if h.pool == nil || !h.pool.Release(h) {
		return false
	}
	a.Spawn.Items[slot] = Handle[OwnedItem]{}
	return true
}

func (b *BattleRuntime) protectEquipment(a *BattleActor, item *character.Item) (bool, bool) {
	owner := b.equipmentOwner(a)
	if owner == nil {
		return false, false
	}
	limit := 28
	if owner.Player != nil {
		limit = len(owner.Player.Items)
	}
	for slot := 8; slot < limit; slot++ {
		charm := owner.battleItem(slot)
		if charm == nil || charm.Fields[63] == 0 || charm.Fields[45] != 17 {
			continue
		}
		v, _ := owner.view(nil)
		text := b.notices.Messages[355]
		var msg strings.Builder
		msg.WriteString("CHT|14|4|3|0|")
		for _, value := range []string{v.Name[:min(32, len(v.Name))], wearName(item), charm.Text[1]} {
			before, after, ok := strings.Cut(text, "%s")
			if !ok {
			}
			msg.WriteString(before)
			msg.WriteString(value)
			text = after
		}
		msg.WriteString(text)
		if !b.Deferred.Append(msg.String()) {
			return false, false
		}
		if owner.Player != nil {
			if b.notices.EquipmentChange == nil || !b.notices.EquipmentChange(owner.Number, -1, slot) {
				return false, false
			}
		} else if charm.Fields[9] > 1 {
			charm.Fields[9]--
		} else if !owner.releaseEnemyItem(slot) {
			return false, false
		}
		return true, true
	}
	return false, true
}

func (b *BattleRuntime) restoreDurability(source, target int) (uint32, bool) {
	if !b.wearHit(target) {
		return 0, false
	}
	return b.restoreEquipment(source, target)
}

func (b *BattleRuntime) restoreEquipment(source, target int) (uint32, bool) {
	e, a := b.actorAt(target)
	_, attacker := b.actorAt(source)
	if a == nil || attacker == nil {
		return 0, false
	}
	if b.equipmentExempt(attacker) && b.equipmentExempt(a) {
		return 0, true
	}
	if e.Actor.Mount == a {
		a = &e.Actor
	}
	var flags uint32
	for slot := 0; slot < a.equipmentSlots(); slot++ {
		item := a.battleItem(slot)
		if item == nil || !item.Enabled || item.Fields[65] > 0 {
			continue
		}
		if item.Fields[4]&0x20 != 0 {
			item.Fields[65] = 0
		} else if protected, ok := b.protectEquipment(a, item); !ok {
			return 0, false
		} else if protected {
			item.Fields[65] = item.Fields[71]
		}
		flags = 0x2000000
	}
	// The two native break indicators are added, including when both set the same bit.
	return flags + a.durabilityFlags(), true
}
