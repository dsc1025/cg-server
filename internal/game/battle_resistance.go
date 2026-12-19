package game

import (
	"fmt"
	"strings"
)

func (a *BattleActor) resistance(index int) int32 {
	if a.Player != nil {
		return a.Player.Status.Modifiers[7+index]
	}
	if a.Pet != nil {
		return a.Pet.Status.Modifiers[7+index]
	}
	return a.resistances[index]
}

func (t battleTargets) skillResistance(a *BattleActor, ailment int, scratch *int32) (int32, int32, bool) {
	skills := t.data.Skills
	if skills == nil {
		return 0, 0, false
	}
	key := [6]string{"PO:", "SL:", "ST:", "YO:", "CN:", "AA:"}[ailment]
	var resist, percent int32
	check := func(id, limit int32) (bool, bool) {
		tech := inputTech(skills, id)
		if tech == nil || a.Player != nil && tech.Fields[3] > limit {
			return false, true
		}
		if tech.Fields[2] != int32(13+ailment) && (skills.TechIndex[id] >= 3 || tech.Type != 8001 || !strings.Contains(tech.Text[2], key)) {
			return false, true
		}
		for i, k := range [2]string{key, "AC:"} {
			_, raw, found := strings.Cut(tech.Text[2], k)
			if !found {
				continue
			}
			fmt.Sscanf(raw, "%d", scratch)
			n, ok := t.skillOption(a, t.data, tech, k, *scratch)
			if !ok {
				return false, false
			}
			if i == 0 {
				resist, *scratch = n, n
			} else {
				percent = n
			}
		}
		return true, true
	}
	if a.Player != nil {
		for _, skill := range a.Player.Skills {
			limit := skills.Limit(skill.ID, a.Player.State.MainJob)
			for i := len(skill.Techs) - 1; i >= 0; i-- {
				if found, ok := check(skill.Techs[i], limit); found || !ok {
					return resist, percent, ok
				}
			}
		}
	} else {
		techs := a.enemyTechs
		if a.Pet != nil {
			techs = a.Pet.Skills
		}
		for i := 9; i >= 0; i-- {
			if found, ok := check(techs[i], 0); found || !ok {
				return resist, percent, ok
			}
		}
	}
	return 0, 0, true
}

func statusResistance(chance, duration, stat, skill, percent int32, flags uint32) (int32, int32) {
	if flags&1 == 0 {
		chance -= stat * chance / 100
	}
	if flags&2 == 0 && skill != 0 {
		switch {
		case flags&4 == 0:
			chance -= skill
		case chance > 0 && skill < 100:
			chance = max(1, (100-skill)*chance/100)
		default:
			chance = 0
		}
	}
	if duration < 1 {
		return 0, 0
	}
	if flags&2 == 0 && percent != 0 {
		if percent < -99 {
			return 0, 0
		}
		duration = max(1, (percent+100)*duration/100)
	}
	return max(0, chance) * 100, duration
}
