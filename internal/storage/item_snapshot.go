package storage

import (
	"github.com/dsc1025/cg-server/internal/character"
	"maps"
	"slices"
)

func (b *Bundle) snapshotItems(l *character.Login) error {
	if l.Items == nil || l.Bank == nil || l.Pets == nil || l.BankPets == nil {
		return ErrConflict
	}
	current := make(map[slot]*character.Item)
	seen := make(map[*character.Item]bool)
	var order []slot
	add := func(key slot, item *character.Item) bool {
		if item == nil {
			return true
		}
		if seen[item] || current[key] != nil || key.place < 0 {
			return false
		}
		seen[item] = true
		current[key] = item
		order = append(order, key)
		return true
	}
	for i, item := range l.Items {
		if !add(slot{0, i}, item) {
			return ErrConflict
		}
	}
	for _, i := range slices.Sorted(maps.Keys(l.Bank)) {
		if !add(slot{1, i}, l.Bank[i]) {
			return ErrConflict
		}
	}
	for _, i := range slices.Sorted(maps.Keys(l.House)) {
		if i >= 20 || l.House[i] == nil || !add(slot{2, i}, l.House[i]) {
			return ErrConflict
		}
	}
	for group, pets := range []map[int]*character.Pet{l.Pets, l.BankPets, l.HousePets} {
		pool := [...]int{20, 25, 40}[group]
		for _, i := range slices.Sorted(maps.Keys(pets)) {
			if pets[i] == nil || i < 0 {
				return ErrConflict
			}
			for pos, item := range pets[i].Equipment {
				if !add(slot{pool, pool*100 + i*10 + pos}, item) {
					return ErrConflict
				}
			}
		}
	}
	var rows Rows
	write := func(key slot, row []Cell) {
		item := current[key]
		fresh := row == nil
		if fresh {
			row = make([]Cell, 96)
			row[90], row[93] = intCell(int32(key.pool)), intCell(int32(key.place))
			row[91], row[92] = b.Main[265], b.Main[49]
		}
		for i, n := range item.Fields {
			if i >= 77 {
				i += 17
			}
			if old, _ := number(row[i]); fresh || int32(old) != n {
				row[i] = intCell(n)
			}
		}
		for i, text := range item.Text {
			if fresh || row[77+i].Text != text {
				row[77+i] = Cell{text, true}
			}
		}
		rows = append(rows, row)
		delete(current, key)
	}
	original := make(map[slot]bool)
	for _, row := range b.Items {
		key, err := (relation{width: 96, pool: 90, place: 93}).position(row)
		if err != nil || original[key] {
			return ErrConflict
		}
		original[key] = true
		switch key.pool {
		case 0, 1, 2, 20, 25, 40:
			if key.pool == 2 && l.House == nil || key.pool == 40 && l.HousePets == nil {
				rows = append(rows, row)
				continue
			}
			if current[key] != nil {
				write(key, row)
			}
		default:
			return ErrConflict
		}
	}
	for _, key := range order {
		if current[key] != nil {
			write(key, nil)
		}
	}
	b.Items = rows
	return nil
}
