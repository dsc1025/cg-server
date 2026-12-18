package storage

import (
	"github.com/dsc1025/cg-server/internal/character"
	"slices"
	"strconv"
)

type Placement struct {
	Pet               bool
	Slot, Floor, X, Y int
	Row               []Cell
	Equipment         [5][]Cell
}
type HousePool interface {
	Place(Placement) (int, error)
	Release(pet bool, id int)
}
type Placed struct {
	Pet      bool
	Slot, ID int
}

func integerCell(n int) Cell { return Cell{Text: strconv.Itoa(n), Valid: true} }

// RestoreHouse transfers rows to the map only after every placement succeeds.
// Retained rows still belong to this character, including inactive house pets.
func (b *Bundle) RestoreHouse(k character.Key, l Limits, floor int, pool HousePool) ([]Placed, error) {
	if floor <= 0 || floor > 1<<31-1 || pool == nil {
		return nil, ErrConflict
	}
	if e := b.Validate(k, l); e != nil {
		return nil, e
	}
	var items [20][]Cell
	var pets [5][]Cell
	var equipment [5][5][]Cell
	for _, row := range b.Pets {
		if n, _ := number(row[98]); n != 2 {
			continue
		}
		i, _ := number(row[101])
		flag, e := number(row[56])
		if e != nil {
			return nil, e
		}
		if flag == 0 {
			pets[i] = row
		}
	}
	var retainedItems, retainedPets Rows
	for _, row := range b.Items {
		n, _ := number(row[90])
		i, _ := number(row[93])
		if n == 2 {
			items[i] = row
			continue
		}
		if n == 40 && pets[(i-4000)/10] != nil {
			equipment[(i-4000)/10][i%10] = slices.Clone(row)
			continue
		}
		retainedItems = append(retainedItems, row)
	}
	for _, row := range b.Pets {
		n, _ := number(row[98])
		i, _ := number(row[101])
		if n != 2 || pets[i] == nil {
			retainedPets = append(retainedPets, row)
		}
	}
	var pending []Placement
	for _, pet := range []bool{false, true} {
		rows, idx := items[:], 75
		if pet {
			rows, idx = pets[:], 71
		}
		for i, r := range rows {
			if r == nil {
				continue
			}
			x, e := number(r[idx])
			if e != nil {
				return nil, e
			}
			y, e := number(r[idx+1])
			if e != nil {
				return nil, e
			}
			v := Placement{Pet: pet, Slot: i, Floor: floor, X: x, Y: y, Row: slices.Clone(r)}
			if pet {
				v.Row[0] = integerCell(3)
				v.Row[3] = integerCell(3)
				v.Row[4] = integerCell(floor)
				v.Row[5] = integerCell(x)
				v.Row[6] = integerCell(y)
				v.Equipment = equipment[i]
			}
			pending = append(pending, v)
		}
	}
	var out []Placed
	seen := map[[2]int]bool{}
	for _, v := range pending {
		id, e := pool.Place(v)
		key := [2]int{0, id}
		if v.Pet {
			key[0] = 1
		}
		if e != nil || id < 0 || seen[key] {
			for i := len(out) - 1; i >= 0; i-- {
				pool.Release(out[i].Pet, out[i].ID)
			}
			if e == nil {
				e = ErrConflict
			}
			return nil, e
		}
		seen[key] = true
		out = append(out, Placed{v.Pet, v.Slot, id})
	}
	b.Items, b.Pets = retainedItems, retainedPets
	return out, nil
}
