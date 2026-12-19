package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
)

func tribeRate(attacker, defender int32) int32 {
	if uint32(attacker) >= 12 || uint32(defender) >= 12 {
		return 0
	}
	rates := [12][12]int32{
		{0, 0, -20, 0, 10, 0, 20, 0, -15, -20, -20, -20},
		{0, 0, 0, 20, 0, 0, 10, -15, -20, -20, -20, -20},
		{20, 0, 0, -15, 0, -20, 0, 0, 10, -20, -20, -20},
		{0, -20, 10, 0, 20, 0, -15, 0, 0, -20, -20, -20},
		{-15, 0, 0, -20, 0, 10, 0, 20, 0, -20, -20, -20},
		{0, 0, 20, 0, -15, 0, -20, 10, 0, -20, -20, -20},
		{-20, -15, 0, 10, 0, 20, 0, 0, 0, -20, -20, -20},
		{0, 10, 0, 0, -20, -15, 0, 0, 20, -20, -20, -20},
		{10, 20, -15, 0, 0, 0, 0, -20, 0, -20, -20, -20},
		{10, 10, 10, 10, 10, 10, 10, 10, 10, 0, -15, 5},
		{10, 10, 10, 10, 10, 10, 10, 10, 10, 5, 0, -15},
		{10, 10, 10, 10, 10, 10, 10, 10, 10, -15, 5, 0},
	}
	return rates[attacker][defender]
}

func equipmentTribe(l *character.Login, slot int, d *resource.Data, weapon bool) (int32, bool) {
	if slot >= len(l.Items) {
		return 0, false
	}
	item := l.Items[slot]
	if item == nil || !item.Usable(l, nil, d.Skills) {
		return 0, false
	}
	if weapon {
		if item.Category() != 2 || item.Fields[3] == 7 {
			return 0, false
		}
	} else if (slot == 2 || slot == 3) && item.Fields[3] != 7 {
		return 0, false
	}
	return item.Fields[77], true
}

func itemTribe(id int32, defs *resource.Enemies) (int32, bool) {
	if id >= 0 && defs != nil {
		for i := len(defs.Bases) - 1; i >= 0; i-- {
			f := &defs.Bases[i].Fields
			if f[0] == id {
				return f[3], true
			}
		}
	}
	return 0, false
}

func strikeTribeRate(a, dst damageActor, l *character.Login, d *resource.Data) int32 {
	rate := tribeRate(a.tribe, dst.effectiveTribe)
	if a.Kind != 1 || l == nil {
		return rate
	}
	for slot := 2; slot <= 3; slot++ {
		id, eligible := equipmentTribe(l, slot, d, true)
		if !eligible {
			continue
		}
		if tribe, ok := itemTribe(id, d.Enemies); ok {
			rate += tribeRate(tribe, dst.effectiveTribe)
		}
		break
	}
	// battle_tribe.c uses the attacker's armor even when checking the defender.
	if dst.Kind == 1 {
		var armor int32
		for slot := 0; slot < 7; slot++ {
			if id, ok := equipmentTribe(l, slot, d, false); ok {
				if tribe, ok := itemTribe(id, d.Enemies); ok {
					armor += tribeRate(a.effectiveTribe, tribe)
				}
			}
		}
		rate += armor / 4
	}
	return rate
}
