package storage

import "github.com/dsc1025/cg-server/internal/character"

func (s Selected) DecodeLogin() (*character.Login, error) {
	b, l := s.Bundle, s.Limits
	if l.Skills < 1 || l.Skills > 30 || l.Bag < 0 || l.Bag > 108 {
		return nil, ErrConflict
	}
	if err := b.Validate(s.Lock.Key, l); err != nil {
		return nil, err
	}
	state, err := b.Main.Decode()
	if err != nil {
		return nil, err
	}
	x := &character.Login{State: state, Skills: make([]character.Skill, l.Skills), Items: make([]*character.Item, l.Bag), Bank: map[int]*character.Item{}, House: map[int]*character.Item{}, Pets: map[int]*character.Pet{}, BankPets: map[int]*character.Pet{}, HousePets: map[int]*character.Pet{}}
	// Validate has checked every non-NULL numeric cell.
	num := func(c Cell) int32 { v, _ := number(c); return int32(v) }
	fill := func(dst []int32, row []Cell) {
		for i := range dst {
			dst[i] = num(row[i])
		}
	}
	for i := range x.Skills {
		x.Skills[i] = character.Skill{ID: -1, Level: 1, Sequence: -1}
	}
	for _, r := range b.Skills {
		x.Skills[num(r[2])] = character.Skill{ID: num(r[3]), Level: num(r[4]), Experience: num(r[5]), Sequence: num(r[6])}
	}
	pools := [3]map[int]*character.Pet{x.Pets, x.BankPets, x.HousePets}
	for _, r := range b.Pets {
		p := &character.Pet{Flags: uint32(num(r[102])), Capacity: num(r[103]), UUID: r[104].Text}
		fill(p.Fields[:], r)
		fill(p.Skills[:], r[73:])
		fill(p.Sequences[:], r[83:])
		fill(p.Bonus[:], r[105:])
		for i := range p.Text {
			p.Text[i] = r[93+i].Text
		}
		pools[num(r[98])][int(num(r[101]))] = p
	}
	for _, r := range b.Items {
		item := &character.Item{Enabled: true}
		fill(item.Fields[:77], r)
		fill(item.Fields[77:], r[94:])
		for i := range item.Text {
			item.Text[i] = r[77+i].Text
		}
		pool, place := int(num(r[90])), int(num(r[93]))
		switch pool {
		case 0:
			x.Items[place] = item
		case 1:
			x.Bank[place] = item
		case 2:
			x.House[place] = item
		case 20, 25, 40:
			owner := x.Pets
			if pool == 25 {
				owner = x.BankPets
			} else if pool == 40 {
				owner = x.HousePets
			}
			p := owner[(place-pool*100)/10]
			if p == nil || place%10 >= len(p.Equipment) {
				return nil, ErrConflict
			}
			p.Equipment[place%10] = item
			p.Weight += item.Fields[78]
		default:
			return nil, ErrConflict
		}
	}
	return x, nil
}
