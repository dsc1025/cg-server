package character

import (
	"github.com/dsc1025/cg-server/internal/resource"
	"slices"
)

func (l *Login) WorkPet(rank int32, mode int, limit bool) int {
	bounds := [15][2]int32{{0, 0}, {1, 15}, {9, 22}, {16, 29}, {23, 36}, {30, 43}, {37, 50}, {44, 57}, {51, 64}, {58, 70}, {65, 78}, {72, 85}, {79, 92}, {86, 99}, {93, 106}}
	level := l.RidingLevel()
	if level < 1 || mode >= 0 && level != rank || !slices.ContainsFunc(l.Skills, func(s Skill) bool { return s.ID == 1009 }) {
		return -1
	}
	element := (l.Items[7].Fields[0] - 9401) % 40 / 10
	for slot := range 5 {
		pet := l.Pets[slot]
		if pet == nil || pet.Fields[56] != 0 || pet.Fields[70] != 2 || pet.Fields[18+element] < 50 || !slices.ContainsFunc(pet.Skills[:], func(id int32) bool { return id >= 40330 && id <= 40332 }) {
			continue
		}
		n := pet.Fields[8]
		if limit && (level >= 15 && n < 100 || level < 15 && (n < bounds[level][0] || n > bounds[level][1])) {
			continue
		}
		cost := int32(0)
		switch mode {
		case 0:
			cost = level * 8
		case 1, 2:
			cost = (level + 1) / 2
		case 3, 4:
			cost = level * 2
		case 5:
			cost = level * 5
		}
		if pet.Fields[10] >= cost {
			return slot
		}
	}
	return -1
}

func (l *Login) WorkExperience(slot int, rank, weight, base int32, fever bool, defs *resource.Skills) int32 {
	skill := l.Skills[slot]
	index, ok := defs.SkillIndex[skill.ID]
	if !ok || skill.Level < 1 || skill.Level >= defs.Limit(skill.ID, l.State.MainJob) {
		return 0
	}
	f := defs.Skills[index].Fields
	if f[15] == 1 {
		return 0
	}
	rate := max(float32(0.1), min(1, float32(f[11]/1000)))
	factor := float32(min(rank, skill.Level))
	switch f[10] {
	case 0:
		if weight < 0 {
			weight = 1
		}
		factor = factor * float32(weight) / float32(skill.Level)
	case 1, 2, 3:
		factor /= float32(skill.Level)
		if f[10] != 3 {
			factor *= 15
		}
	default:
		return 0
	}
	amount := float32(base) * (factor * rate)
	if fever {
		amount += amount
	}
	if l.State.JobAncestry == f[16] && f[17] > 0 {
		amount = float32(f[17]) * amount / 100
	}
	if amount < 0.5 {
		return 0
	}
	amount = float32(max(1, trunc(float64(amount))))
	if skill.ID == 217 {
		amount *= 1.5
	}
	return trunc(float64(amount))
}

func (a *State) WorkFame(def *resource.Skill, rank, level, maximum int32, success, gather, production bool) int32 {
	if a.JobAncestry != def.Fields[16] {
		return 0
	}
	activity := int32(1)
	if gather {
		activity = 0
	}
	if a.MainJob == 1 {
		return activity
	}
	if success {
		cap := int32(160999)
		switch {
		case uint32(a.JobAncestry)-200 < 170:
			cap = 47999
		case uint32(a.JobAncestry)-370 < 80:
			cap = 57999
		case uint32(a.JobAncestry)-450 < 30:
			cap = 43999
		}
		if a.Fame > cap || a.FameGetValue < 1 {
			a.Fame = min(a.Fame, cap)
			return activity
		}
		switch {
		case gather:
			activity = 2
		case production:
			activity = 30
			if def.Fields[0] == 215 || def.Fields[0] == 216 {
				activity = 10
			}
			if rank >= level/2 {
				activity *= 2
			}
		case a.JobAncestry == 390 || a.JobAncestry == 400:
			activity = 50
		default:
			activity = 60
		}
		a.Fame += activity
		a.FameGetValue -= activity
	}
	a.Fame = min(maximum, a.Fame)
	a.FameGetValue = max(0, a.FameGetValue)
	return activity
}

func (a *State) WorkChance(skill Skill, level, rank int32, repair, assisted bool) int32 {
	base := (level*10 + 50 - rank*10 + skill.ExperienceAdjustment) * 100
	stat := float64(a.Dex-50)*0.16 + float64(a.Intelligence-50)*0.84
	if repair {
		stat = float64(a.Power-50)*0.5 + float64(a.Dex-50)*0.5
	}
	chance := trunc(stat*0.1 + float64(base))
	if repair && assisted {
		chance += 1000
	}
	return max(0, chance)
}

func (item *Item) Repair(assisted bool) {
	maximum, current := item.Fields[13], item.Fields[65]
	value := float64(maximum-current)*0.5 + float64(current)
	if assisted {
		value = float64(maximum*3+current*2) * 0.2
	}
	item.Fields[13] = max(1, trunc(value))
	item.Fields[65] = item.Fields[13]
}

func (item *Item) Stamp(name, key string) bool {
	f := &item.Fields
	if f[4]&1 != 0 && item.Text[4] != "" || f[3] == 47 || f[10] >= 2 {
		return false
	}
	if f[4]&2 != 0 && item.Text[4] == key {
		item.Mark("", "")
	} else {
		f[4] = f[4]&^1 | 2
		item.Text[2], item.Text[4] = name, key
	}
	return true
}

func (item *Item) Mark(text, key string) {
	if text == "" {
		item.Text[2], item.Text[4] = "", ""
		item.Fields[4] &^= 3
	} else {
		item.Text[2], item.Text[4] = text, key
		item.Fields[4] = item.Fields[4]&^2 | 1
	}
}
