package character

import (
	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/resource"
)

type EquipmentSlot struct {
	Owner, Slot int
}

func (l *Login) emptyBag(page int) int {
	limit := min(len(l.Items), int(l.State.ItemLimit))
	for _, start := range [...]int{8 + page*20, 8} {
		for i := start; i < limit; i++ {
			if l.Items[i] == nil {
				return i
			}
		}
	}
	return -1
}

func (l *Login) itemSlot(pos EquipmentSlot) **Item {
	if pos.Slot < 0 || pos.Owner < 0 || pos.Owner > 5 {
		return nil
	}
	if pos.Owner == 0 {
		if pos.Slot < 8 || pos.Slot >= min(len(l.Items), int(l.State.ItemLimit)) {
			return nil
		}
		return &l.Items[pos.Slot]
	}
	pet := l.Pets[pos.Owner-1]
	if pet == nil || pet.Fields[0] != 3 || pet.Fields[56] != 0 || pos.Slot >= min(5, int(pet.Fields[32])) {
		return nil
	}
	return &pet.Equipment[pos.Slot]
}

func petFits(i *Item, pet *Pet, slot int) bool {
	if i == nil {
		return true
	}
	if i.Fields[63] == 0 || i.Fields[11] == 1 && pet.Fields[8] < 1 || i.Fields[11] > 1 && pet.Fields[8] < (i.Fields[11]-1)*10 {
		return false
	}
	switch i.Fields[3] {
	case 56:
		return slot == 0
	case 58, 59:
		return slot == 1
	case 60:
		return slot == 2
	case 57, 61:
		return slot == 3 || slot == 4
	}
	return false
}

func (l *Login) MovePetEquipment(from, to EquipmentSlot, page int, d *resource.Data, cfg config.Primary) ([]EquipmentSlot, int32) {
	if from == to || from.Owner == 0 && to.Owner == 0 || page < 0 || page > 4 {
		return nil, 0
	}
	if to.Slot < 0 && to.Owner == 0 {
		to.Slot = l.emptyBag(page)
		if to.Slot < 0 {
			return nil, 509
		}
	}
	src, dst := l.itemSlot(from), l.itemSlot(to)
	if src == nil || dst == nil || *src == nil {
		return nil, 0
	}
	if to.Owner == 0 && *dst != nil {
		pet := l.Pets[from.Owner-1]
		if !(*dst).Usable(l, pet, d.Skills) {
			to.Slot = l.emptyBag(page)
			dst = l.itemSlot(to)
			if dst == nil {
				return nil, 516
			}
		}
	}
	if from.Owner != 0 && !petFits(*dst, l.Pets[from.Owner-1], from.Slot) || to.Owner != 0 && !petFits(*src, l.Pets[to.Owner-1], to.Slot) {
		return nil, 516
	}
	var updates []EquipmentSlot
	var conflict, empty **Item
	petPos, bagPos, incoming := to, from, *src
	if to.Owner == 0 {
		petPos, bagPos, incoming = from, to, *dst
	}
	if incoming != nil && petPos.Slot >= 3 {
		other := EquipmentSlot{petPos.Owner, 7 - petPos.Slot}
		if other != bagPos {
			ptr := l.itemSlot(other)
			if ptr != nil && *ptr != nil && (*ptr).Fields[3] == incoming.Fields[3] {
				free := EquipmentSlot{0, l.emptyBag(page)}
				if bagPos.Owner != 0 || free.Slot < 0 {
					return nil, 516
				}
				conflict, empty = ptr, l.itemSlot(free)
				updates = append(updates, other, free)
			}
		}
	}
	rules, err := ReadStatRules(cfg)
	if err != nil {
		return nil, 516
	}
	if conflict != nil {
		*empty, *conflict = *conflict, nil
		(*empty).Enabled = false
	}
	*src, *dst = *dst, *src
	for _, pos := range [...]EquipmentSlot{from, to} {
		if pos.Owner == 0 {
			if item := l.Items[pos.Slot]; item != nil {
				item.Enabled = false
			}
			continue
		}
		pet := l.Pets[pos.Owner-1]
		if pet.restore(l, d, rules, cfg) != nil || pet.Weight > pet.Capacity && *l.itemSlot(pos) != nil {
			return nil, 516
		}
	}
	return append(updates, to, from), 0
}
