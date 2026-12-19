package character

func (l *Login) OrderSkill(source, destination int) (int, bool) {
	skills := l.Skills
	if source < 0 || source >= len(skills) || skills[source].ID < 0 {
		return 0, false
	}
	if destination < 0 {
		seq := int32(2000000000)
		for i, skill := range skills {
			if i == source || skill.ID < 0 {
				continue
			}
			cur, base := skill.Sequence, skills[source].Sequence
			if destination < 0 || seq < base && seq < cur || seq >= base && base < cur && cur < seq {
				destination, seq = i, cur
			}
		}
	}
	if destination < 0 || destination >= len(skills) || skills[destination].ID < 0 {
		return 0, false
	}
	skills[source].Sequence, skills[destination].Sequence = skills[destination].Sequence, skills[source].Sequence
	return destination, true
}

func (p *Pet) OrderSkill(source, destination int) {
	limit := min(int(p.Fields[52]), len(p.Skills))
	if source < 0 || source >= limit || p.Skills[source] < 0 {
		return
	}
	if destination < 0 {
		destination = source - 1
		if source == 0 {
			destination = 1
		}
	}
	if destination >= limit {
		return
	}
	p.Skills[source], p.Skills[destination] = p.Skills[destination], p.Skills[source]
	for _, slot := range [...]int{source, destination} {
		p.renewSkillSequence(slot)
	}
}

func (p *Pet) SetTechnique(slot int, id int32) {
	p.Skills[slot] = id
	p.renewSkillSequence(slot)
}

func (p *Pet) renewSkillSequence(slot int) {
	var highest int32
	for i, id := range p.Skills {
		if i != slot && id != -1 {
			highest = max(highest, p.Sequences[i])
		}
	}
	p.Sequences[slot] = highest + 1
}
