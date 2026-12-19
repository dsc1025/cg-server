package game

import (
	"fmt"
	"slices"
)

func (t battleTargets) fever(a *BattleActor) bool {
	return t.notices.SkillFever != nil && t.notices.SkillFever(a.Number, t.Now)
}

func (t battleTargets) gainSkill(e *BattleEntry, slot int, passive bool) bool {
	a := &e.Actor
	l := a.Player
	if l == nil || l.State.WhichType != 1 || t.Type == 2 || l.State.OtherFlags&1 == 0 && t.SkillFlags&4 != 0 {
		return true
	}
	message := t.notices.SkillMessage
	reject := func(id int32) bool {
		if message != nil {
			message(a.Number, id, 0, 0)
		}
		return true
	}
	if e.Fields[3]&4 != 0 {
		return reject(726)
	}
	defs := t.data.Skills
	if defs == nil {
		return true
	}
	var id, grade int32
	explicit := slot >= 0
	if explicit {
		if slot >= len(l.Skills) {
			return false
		}
		id = l.Skills[slot].ID
	} else {
		tech := inputTech(defs, a.Commands[0].Tech)
		if tech == nil {
			return true
		}
		id, grade = tech.Fields[2], tech.Fields[3]
	}
	i, found := defs.SkillIndex[id]
	if !found {
		return !explicit
	}
	f := defs.Skills[i].Fields
	if !explicit {
		if f[15] == 1 {
			return true
		}
		for j, s := range l.Skills {
			if s.ID == f[0] {
				slot = j
				break
			}
		}
		if slot < 0 {
			return reject(727)
		}
	}
	if slot >= 30 {
		return false
	}
	s := &l.Skills[slot]
	limit := defs.Limit(id, l.State.MainJob)
	if limit <= s.Level {
		return reject(725)
	}
	factor := float32(10)
	if !explicit {
		factor = float32(max(1, grade)) / float32(max(1, s.Level)) * 10
	}
	// Startup uses scale 1 and zero-initialized divisors, clamped to 1.
	rate := min(float32(1), max(float32(.1), float32(f[11]/1000)))
	amount := factor * rate
	if t.notices.SkillRate != nil {
		amount *= float32(*t.notices.SkillRate)
	}
	if t.fever(a) {
		amount += amount
	}
	if l.State.JobAncestry == f[16] && f[17] > 0 {
		amount = float32(f[17]) * amount / 100
	}
	gain := speedInt(amount)
	if tenths := speedInt(amount * 10); tenths < 10 {
		gain = 0
		if tenths > 4 {
			gain = 1
		}
	}
	s.Experience += gain
	a.SkillExperience += gain
	e.Fields[11+slot] += gain
	if message != nil && l.State.DataFlags1&2 != 0 {
		message(a.Number, 724, e.Fields[11+slot], s.Experience)
	}
	threshold := func(level int32) int32 {
		values := defs.Experience[f[8]]
		if level < 0 || int(level) >= len(values) {
			return -1
		}
		return values[level]
	}
	changed := s.Experience >= threshold(s.Level)
	success := true
	if changed {
		s.Level++
		l.State.Charm = min(100, l.State.Charm+1)
		e.Fields[41] |= 1 << slot
		if s.Level >= limit {
			s.Level = limit
			s.Experience = threshold(limit - 1)
		}
		if len(t.skillUpdates) < 20 {
			t.skillUpdates = append(t.skillUpdates, t.positionOf(a.Number))
		} else {
			success = passive
		}
	}
	if notify := t.notices.SkillUpdated; notify != nil && !notify(a.Number, slot, changed, false) && !passive {
		return false
	}
	return success
}

func (t battleTargets) passiveExperience(side, slot int) bool {
	e := &t.Roster[side][slot]
	if e.Actor.Player == nil || t.data.Skills == nil {
		return true
	}
	applied := &t.passiveGains[side][slot]
	for i, s := range e.Actor.Player.Skills {
		bit := uint32(1) << i
		if *applied&bit != 0 || !slices.Contains(t.data.Skills.Passive, s.ID) {
			continue
		}
		if !t.gainSkill(e, i, true) {
			return false
		}
		*applied |= bit
	}
	return true
}

func (b *BattleRuntime) flushSkillUpdates() bool {
	if len(b.skillUpdates) == 0 {
		return true
	}
	if !b.Output.Append("SUP|") {
		return false
	}
	for _, p := range b.skillUpdates {
		if !b.Output.Append(fmt.Sprintf("%X|", uint32(p))) {
			return false
		}
	}
	b.skillUpdates = b.skillUpdates[:0]
	return b.Output.Append("FF|")
}

func (t battleTargets) ridingExperience() bool {
	for side := range t.Roster {
		for slot := 0; slot < 10; slot++ {
			e := &t.Roster[side][slot]
			a := &e.Actor
			l := a.Player
			if l == nil {
				continue
			}
			riding := a.Mount != nil
			if t.notices.RidingTurn != nil {
				riding = t.notices.RidingTurn(a.Number)
			}
			if !riding || t.Type == 2 || t.SkillFlags&4 != 0 || e.Fields[3]&4 != 0 || t.data.Skills == nil {
				continue
			}
			for i, s := range l.Skills {
				if s.ID != 1009 {
					continue
				}
				if i >= 30 {
					return false
				}
				if s.Level >= t.data.Skills.Limit(1009, l.State.MainJob) {
					break
				}
				amount := int32(10)
				if t.fever(a) {
					amount = 20
				}
				result, ok := l.AddSkillExperience(i, amount, t.data.Skills)
				if !ok {
					return false
				}
				if result.Changed && t.notices.SkillUpdated != nil && !t.notices.SkillUpdated(a.Number, i, result.LevelChanged, true) {
					return false
				}
				if result.LevelChanged {
					e.Fields[41] |= 1 << i
				}
				a.SkillExperience += amount
				e.Fields[11+i] += amount
				break
			}
		}
	}
	return true
}
