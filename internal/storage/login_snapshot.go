package storage

import "github.com/dsc1025/cg-server/internal/character"

func (b Bundle) LoginSnapshot(k character.Key, l *character.Login, state character.State, petEat [5]int32) (Snapshot, error) {
	snap, err := b.Freeze(k, state)
	if err != nil {
		return Snapshot{}, err
	}
	if err := snap.data.snapshotItems(l); err != nil {
		return Snapshot{}, err
	}
	for _, row := range snap.data.Skills {
		if len(row) != 7 {
			return Snapshot{}, ErrConflict
		}
		slot, err := number(row[2])
		if err != nil || slot < 0 || slot >= len(l.Skills) {
			return Snapshot{}, ErrConflict
		}
	}
	snap.data.Skills = snap.data.Skills[:0]
	for slot, skill := range l.Skills {
		if skill.ID == -1 {
			continue
		}
		snap.data.Skills = append(snap.data.Skills, []Cell{
			snap.data.Main[265], snap.data.Main[49], intCell(int32(slot)), intCell(skill.ID),
			intCell(skill.Level), intCell(skill.Experience), intCell(skill.Sequence),
		})
	}
	if err := snap.data.snapshotPets(l, petEat); err != nil {
		return Snapshot{}, err
	}
	return snap, nil
}
