package character

import "github.com/dsc1025/cg-server/internal/resource"

type SkillGain struct {
	Changed, Refresh, LevelChanged bool
	Bonuses                        [3]int32
}

func (l *Login) SetSkill(slot int, id int32, defs *resource.Skills, capacity int) bool {
	if !l.AssignSkill(slot, id, defs, capacity) {
		return false
	}
	l.RefreshTechs(slot, defs, capacity)
	return true
}

func (l *Login) AssignSkill(slot int, id int32, defs *resource.Skills, capacity int) bool {
	if slot < 0 || slot >= len(l.Skills) || defs == nil || capacity < 1 {
		return false
	}
	if _, ok := defs.SkillIndex[id]; !ok || id < 0 {
		return false
	}
	var highest int32
	for i, skill := range l.Skills {
		if i != slot && skill.ID != -1 {
			highest = max(highest, skill.Sequence)
		}
	}
	s := &l.Skills[slot]
	s.ID, s.Sequence, s.Techs = id, highest+1, nil
	s.Techs = s.DisplayTechs(defs, l.State.MainJob, capacity)
	return true
}

func (l *Login) RefreshTechs(slot int, defs *resource.Skills, capacity int) {
	if slot < 0 || slot >= len(l.Skills) || defs == nil || capacity < 1 {
		return
	}
	s := &l.Skills[slot]
	s.Techs = nil
	s.techs(defs, defs.Limit(s.ID, l.State.MainJob), capacity, &l.State)
}

func (l *Login) DeleteSkill(slot int) bool {
	if slot < 0 || slot >= len(l.Skills) {
		return false
	}
	s := &l.Skills[slot]
	s.ID, s.Level, s.Experience, s.Techs = -1, 1, 0, nil
	return true
}

func (l *Login) AddSkillExperience(slot int, amount int32, defs *resource.Skills) (SkillGain, bool) {
	var result SkillGain
	a := &l.State
	if a.WhichType != 1 || slot < 0 || slot >= len(l.Skills) || defs == nil {
		return result, false
	}
	s := &l.Skills[slot]
	if amount == 0 || s.Level >= defs.Limit(s.ID, a.MainJob) {
		return result, true
	}
	idx, found := defs.SkillIndex[s.ID]
	if !found {
		return result, false
	}
	f := defs.Skills[idx].Fields
	exp, found := defs.Experience[f[8]]
	if len(exp) > 128 {
		return result, false
	}
	s.Experience += amount
	result.Changed, result.Refresh = true, found
	if s.Level < 0 || int(s.Level) >= len(exp) || exp[s.Level] > s.Experience {
		return result, true
	}
	if a.JobRank > 0 && s.Level > 3 {
		for i, current := range [...]*int32{&a.Power, &a.Dex, &a.Intelligence} {
			delta := f[12+i]
			if total := *current + delta; total > 100 {
				delta = 100 - *current
			} else if total < 0 {
				delta = *current
			}
			result.Bonuses[i] = delta
			*current += delta
		}
	}
	s.Level++
	result.LevelChanged = true
	a.Charm = min(100, a.Charm+1)
	return result, true
}
