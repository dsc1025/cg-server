package character

import (
	"github.com/dsc1025/cg-server/internal/config"
	"github.com/dsc1025/cg-server/internal/resource"
)

func allocatePoint(attributes [5]*int32, points *int32, index int32, player bool) bool {
	if uint32(index) >= 5 || *points <= 0 {
		return false
	}
	total := *points * 100
	for _, a := range attributes {
		total += *a
	}
	limit := total / 2
	if player {
		limit = total >> 1
	}
	if *attributes[index]+99 >= limit {
		return false
	}
	*attributes[index] += 100
	*points--
	return true
}

func (a *State) attributes() [5]*int32 {
	return [5]*int32{&a.Vital, &a.Str, &a.Tough, &a.Quick, &a.Magic}
}

func (a *State) ResetPoints() bool {
	if a.WhichType != 1 {
		return false
	}
	for _, v := range a.attributes() {
		a.LevelUpPoint += *v / 100
		*v = 0
	}
	return true
}

func AdjustAttributes(attributes [5]*int32, changes [5]int32) int {
	var pending [5]int32
	var total int32
	for i, value := range attributes {
		pending[i] = *value + changes[i]*100
		total += pending[i]
	}
	for _, n := range pending {
		if n > total/2 {
			return 2
		}
	}
	for _, n := range pending {
		if n < 0 {
			return 3
		}
	}
	for i, value := range attributes {
		*value = pending[i]
	}
	return 1
}

func (l *Login) AllocatePoint(pet *Pet, index int32, d *resource.Data, cfg config.Primary) (bool, error) {
	if l.State.WhichType != 1 || pet != nil && pet.Fields[0] != 3 {
		return false, ErrStatus
	}
	if l.State.DataFlags1&1 != 0 {
		return false, nil
	}
	a := l.State
	items := l.Items
	var pending Pet
	if pet == nil {
		if !allocatePoint(a.attributes(), &a.LevelUpPoint, index, true) {
			return false, nil
		}
	} else {
		pending = *pet
		f := &pending.Fields
		if !allocatePoint([5]*int32{&f[11], &f[12], &f[13], &f[14], &f[15]}, &f[42], index, false) {
			return false, nil
		}
		items = pet.Equipment[:]
	}
	if d == nil || d.Skills == nil || d.Crafting == nil {
		return false, ErrStatus
	}
	rules, err := ReadStatRules(cfg)
	if err != nil {
		return false, err
	}
	flags := make([][2]bool, len(items))
	for i, item := range items {
		if item != nil {
			flags[i] = [2]bool{item.Enabled, item.Participating}
		}
	}
	if pet == nil {
		var status Status
		status, err = a.RestoreStatus(items, d.Skills, d.Crafting.Suits, rules)
		if err == nil {
			l.State, l.Status = a, status
			return true, nil
		}
	} else if err = pending.restore(l, d, rules, cfg); err == nil {
		*pet = pending
		return true, nil
	}
	for i, item := range items {
		if item != nil {
			item.Enabled, item.Participating = flags[i][0], flags[i][1]
		}
	}
	return false, err
}

func (a *State) AdvanceLevels(p *resource.Progression, maximum int, perLevel int32) (int, bool) {
	if a.WhichType != 1 || a.Level < 0 || p == nil {
		return 0, false
	}
	next := *a
	for next.Level < 1<<31-1 {
		required, ok := p.Experience(false, int(next.Level)+1, maximum)
		if !ok {
			return 0, false
		}
		if required < 0 || next.Exp < required {
			break
		}
		next.Exp -= required
		next.Level++
		next.DuelPoint += next.Level * 10
		next.LevelUpPoint += perLevel
	}
	gained := int(next.Level - a.Level)
	*a = next
	return gained, true
}
