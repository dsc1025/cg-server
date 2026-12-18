package storage

import "github.com/dsc1025/cg-server/internal/character"

func (b Bundle) LoginSnapshot(k character.Key, l *character.Login, state character.State, petEat [5]int32) (Snapshot, error) {
	snap, err := b.Freeze(k, state)
	if err != nil {
		return Snapshot{}, err
	}
	for _, row := range snap.data.Items {
		if len(row) != 96 {
			return Snapshot{}, ErrConflict
		}
		pool, err := number(row[90])
		if err != nil {
			return Snapshot{}, err
		}
		slot, err := number(row[93])
		if err != nil {
			return Snapshot{}, err
		}
		var i *character.Item
		switch pool {
		case 0:
			if slot < 0 || slot >= len(l.Items) {
				return Snapshot{}, ErrConflict
			}
			i = l.Items[slot]
		case 20:
			pet := l.Pets[(slot-2000)/10]
			if slot < 2000 || pet == nil || slot%10 >= 5 {
				return Snapshot{}, ErrConflict
			}
			i = pet.Equipment[slot%10]
		default:
			continue
		}
		if i == nil {
			return Snapshot{}, ErrConflict
		}
		if old, _ := number(row[68]); old == 2 && i.Fields[68] == 1 {
			row[68], row[69] = intCell(1), intCell(i.Fields[69])
		}
	}
	for _, row := range snap.data.Skills {
		slot, err := number(row[2])
		if err != nil || slot < 0 || slot >= len(l.Skills) {
			return Snapshot{}, ErrConflict
		}
		v := l.Skills[slot]
		row[3], row[4], row[5], row[6] = intCell(v.ID), intCell(v.Level), intCell(v.Experience), intCell(v.Sequence)
	}
	for _, row := range snap.data.Pets {
		pool, err := number(row[98])
		if err != nil {
			return Snapshot{}, err
		}
		if pool != 0 {
			continue
		}
		slot, err := number(row[101])
		if err != nil || slot < 0 || slot >= len(petEat) || l.Pets[slot] == nil {
			return Snapshot{}, ErrConflict
		}
		pet := l.Pets[slot]
		for _, i := range []int{9, 10, 16, 37, 70} {
			row[i] = intCell(pet.Fields[i])
		}
		row[46], row[103] = intCell(petEat[slot]), intCell(pet.Capacity)
	}
	return snap, nil
}
