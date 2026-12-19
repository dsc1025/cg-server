package character

import "github.com/dsc1025/cg-server/internal/resource"

func (l *Login) SkillItemSlot(defs *resource.Skills, maximum int32, roll resource.Random) (int, bool, error) {
	n := int(l.State.HaveSkillLimit)
	if l.State.WhichType != 1 || n < 0 || n > len(l.Skills) || defs == nil {
		return -1, false, ErrStatus
	}
	known, eligible := false, false
	for _, skill := range l.Skills[:n] {
		if _, ok := defs.SkillIndex[skill.ID]; !ok {
			continue
		}
		known = true
		if skill.Level < maximum && skill.Level < defs.Limit(skill.ID, l.State.MainJob) {
			eligible = true
			break
		}
	}
	if !eligible {
		return -1, known, nil
	}
	for {
		slot := 0
		if n > 1 {
			if roll == nil {
				return -1, false, ErrStatus
			}
			slot = roll(0, n-1)
			if slot < 0 || slot >= n {
				return -1, false, ErrStatus
			}
		}
		skill := l.Skills[slot]
		if _, ok := defs.SkillIndex[skill.ID]; ok && skill.Level < defs.Limit(skill.ID, l.State.MainJob) {
			return slot, true, nil
		}
	}
}

func (l *Login) AdjustPoints(pet *Pet, changes [5]int32) int {
	attributes := l.State.attributes()
	if pet != nil {
		for i := range attributes {
			attributes[i] = &pet.Fields[11+i]
		}
	}
	return AdjustAttributes(attributes, changes)
}
