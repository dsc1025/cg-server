package storage

import (
	"github.com/dsc1025/cg-server/internal/character"
	"maps"
	"slices"
)

func (b *Bundle) snapshotPets(l *character.Login, eat [5]int32) error {
	seen := make(map[*character.Pet]bool)
	current := make(map[slot]*character.Pet)
	var order []slot
	for group, pets := range []map[int]*character.Pet{l.Pets, l.BankPets, l.HousePets} {
		for _, pos := range slices.Sorted(maps.Keys(pets)) {
			pet := pets[pos]
			if pos < 0 || group != 1 && pos >= len(eat) || pet == nil || seen[pet] {
				return ErrConflict
			}
			key := slot{group, pos}
			current[key] = pet
			order = append(order, key)
			seen[pet] = true
		}
	}
	var rows Rows
	write := func(key slot, row []Cell) {
		pet := current[key]
		fresh := row == nil
		if fresh {
			row = make([]Cell, 110)
			row[98], row[101] = intCell(int32(key.pool)), intCell(int32(key.place))
			row[99], row[100] = b.Main[265], b.Main[49]
		}
		set := func(i int, n int32) {
			if old, _ := number(row[i]); fresh || int32(old) != n {
				row[i] = intCell(n)
			}
		}
		for i, n := range pet.Fields {
			if i == 46 && key.pool == 0 {
				n = eat[key.place]
			}
			if i == 70 && key.pool == 0 && n == 3 {
				n = 0
			}
			set(i, n)
		}
		for i, id := range pet.Skills {
			set(73+i, id)
			set(83+i, pet.Sequences[i])
		}
		for i, text := range pet.Text {
			if fresh || row[93+i].Text != text {
				row[93+i] = Cell{text, true}
			}
		}
		set(102, int32(pet.Flags))
		set(103, pet.Capacity)
		if fresh || row[104].Text != pet.UUID {
			row[104] = Cell{pet.UUID, true}
		}
		for i, n := range pet.Bonus {
			set(105+i, n)
		}
		rows = append(rows, row)
		delete(current, key)
	}
	original := make(map[slot]bool)
	for _, row := range b.Pets {
		key, err := (relation{width: 110, pool: 98, place: 101}).position(row)
		if err != nil || original[key] {
			return ErrConflict
		}
		original[key] = true
		switch key.pool {
		case 0, 1, 2:
			if key.pool == 2 && l.HousePets == nil {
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
	b.Pets = rows
	return nil
}
