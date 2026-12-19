package character

import "github.com/dsc1025/cg-server/internal/resource"

func transferStack(src, dst *Item, quantity int32) (*Item, *Item, bool) {
	f := &src.Fields
	if quantity < 1 || quantity >= f[9] {
		quantity = -1
	}
	if dst != nil && f[0] == dst.Fields[0] && f[63] != 0 && f[63] == dst.Fields[63] && dst.Fields[9] < dst.Fields[10] && f[9] < f[10] {
		if quantity < 1 {
			quantity = f[9]
		}
		moved := min(quantity, dst.Fields[10]-dst.Fields[9])
		dst.Fields[9] += moved
		f[9] -= moved
		if f[9] < 1 {
			src = nil
		}
		return src, dst, false
	}
	if quantity > 0 && dst == nil {
		copyItem := *src
		copyItem.Fields[9] = quantity
		f[9] -= quantity
		return src, &copyItem, false
	}
	return dst, src, true
}

type InventoryMove struct {
	Exchanges [][2]int
	Refresh   []int
	Message   int32
	Equipment bool
	Changed   bool
}

func (l *Login) MoveInventory(from, to int, quantity int32, defs *resource.Skills, crystalLocked bool) InventoryMove {
	var result InventoryMove
	items := l.Items
	if len(items) < 8 || from < 0 || to < 0 || from >= len(items) || to >= len(items) || from == to || items[from] == nil || l.State.WhichType != 1 || l.State.DataFlags1&1 != 0 {
		return result
	}
	swap := func(a, b int) {
		items[a], items[b] = items[b], items[a]
		result.Exchanges = append(result.Exchanges, [2]int{a, b})
		result.Changed = true
	}
	if from >= 8 && to >= 8 {
		var exchanged bool
		items[from], items[to], exchanged = transferStack(items[from], items[to], quantity)
		if exchanged {
			result.Exchanges = append(result.Exchanges, [2]int{from, to})
			result.Changed = true
			return result
		}
		result.Refresh = []int{from, to}
		result.Changed = true
		return result
	}
	if from < 8 && to < 8 {
		if (from+to == 5 && min(from, to) == 2 || from+to == 11 && min(from, to) == 5) && items[from].Usable(l, nil, defs) {
			swap(from, to)
		}
		return result
	}
	bag, target := max(from, to), min(from, to)
	if target == 7 && crystalLocked {
		return result
	}
	result.Equipment = true
	item := items[bag]
	if item == nil {
		swap(from, to)
		items[bag].Enabled = false
	} else {
		if !item.Usable(l, nil, defs) {
			return result
		}
		switch kind := item.Category(); kind {
		case 2:
			if target != 2 && target != 3 {
				return result
			}
			other := 5 - target
			both := items[2] != nil && items[3] != nil
			shield := item.Fields[3] == 7
			if item.Fields[5] != 0 {
				if both {
					free := 8
					for free < len(items) && items[free] != nil {
						free++
					}
					if free == len(items) {
						result.Message = 514
						return result
					}
					swap(other, free)
				} else if items[target] == nil && items[other] != nil {
					target = other
				}
			} else if both {
				if shield != (items[target].Fields[3] == 7) {
					target = other
				}
			} else if items[target] == nil && items[other] != nil && (items[other].Fields[5] == 1 || shield == (items[other].Fields[3] == 7)) {
				target = other
			}
		case 5:
			if target != 5 && target != 6 {
				return result
			}
			if other := items[11-target]; other != nil && other.Fields[3] == item.Fields[3] && items[target] == nil {
				result.Message = 517
				return result
			}
		default:
			if int(kind) != target {
				return result
			}
		}
		swap(bag, target)
		item.Enabled = item.Fields[4]&0x40000000 == 0
	}
	result.Refresh = []int{bag, 0, 1, 2, 3, 4, 5, 6, 7}
	return result
}
