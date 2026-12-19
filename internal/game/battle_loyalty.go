package game

func (t battleTargets) adjustLoyalty(actor *BattleActor, amount int32) bool {
	p := actor.Pet
	if p == nil || p.Fields[0] != 3 {
		return false
	}
	value := p.Fields[51]
	if entry := t.Entry(actor.Owner); entry != nil && entry.Actor.Player != nil {
		l := entry.Actor.Player
		for _, skill := range l.Skills {
			if skill.ID != 71 {
				continue
			}
			skills := t.data.Skills
			if skills == nil {
				return false
			}
			limit := skills.Limit(71, l.State.MainJob)
			level := min(l.State.Level, l.Status.LevelLimit)
			for i := len(skill.Techs) - 1; i >= 0; i-- {
				tech := inputTech(skills, skill.Techs[i])
				if tech == nil || tech.Fields[2] != 71 {
					continue
				}
				training := tech.Fields[3]
				if training > limit || (training-1)*10 > level {
					continue
				}
				job := int32(-1)
				if index, found := skills.SkillIndex[71]; found {
					job = skills.Skills[index].Fields[16]
				}
				if job == l.State.JobAncestry || job == l.State.MainJob {
					training = speedInt(float32(training) * t.notices.TrainingJobRate)
				}
				if training != -1 {
					value = max(-10000, min(10000, value+training+1))
				}
				break
			}
			break
		}
	}
	p.Fields[51] = max(-10000, min(10000, value+amount))
	return true
}
