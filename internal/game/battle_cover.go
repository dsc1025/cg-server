package game

import (
	"fmt"
	"strings"
)

func (a *BattleActor) equipmentFlags() uint32 {
	if a.Pet != nil {
		return 0
	}
	var flags uint32
	for i := 0; i < 8; i++ {
		item := a.battleItem(i)
		if item != nil && item.Enabled && item.Fields[63] != 0 && item.Fields[45] == 13 {
			flags |= 1 << (uint32(item.Fields[46]) & 31)
		}
	}
	return flags
}

func (t battleTargets) strikeOption(a *BattleActor, key string, fallback int32) (int32, bool) {
	skills := t.data.Skills
	if skills == nil {
		return fallback, true
	}
	i, found := skills.TechIndex[a.Commands[0].Tech]
	if !found {
		return fallback, true
	}
	if i < 0 || i >= len(skills.Techs) {
		return 0, false
	}
	tech := &skills.Techs[i]
	_, raw, found := strings.Cut(tech.Text[2], key)
	if !found && key != "DD2:" {
		return fallback, true
	}
	var n int32
	fmt.Sscanf(raw, "%d", &n)
	return t.skillOption(a, t.data, tech, key, n)
}

func capable(fields *[76]int32) bool {
	return fields[66] < 1 && fields[67] < 1 && fields[69] < 1
}

func (t battleTargets) cover(attacker, target, excluded int) (int, bool) {
	_, a := t.actorAt(attacker)
	_, d := t.actorAt(target)
	if a == nil || d == nil {
		return -1, false
	}
	av, _ := a.view(t.data.Enemies)
	dv, _ := d.view(t.data.Enemies)
	cmd := a.Commands[0]
	if av.Ranged(cmd.Action, cmd.Tech) {
		if cmd.Action != 64 && !(cmd.Action == 2506 && a == d) {
			return -1, true
		}
	} else {
		switch cmd.Action {
		case 18, 4000, 28, 38:
			return -1, true
		}
	}
	side, targetSlot := 0, 0
	if target > 9 {
		side = 1
		excluded -= 10
	}
	var choices [10]*BattleActor
	count := 0
	for _, action := range [...]int32{40, 2502} {
		for slot := 0; slot < 10; slot++ {
			e := &t.Roster[side][slot]
			candidate := &e.Actor
			if candidate.Number < 0 {
				continue
			}
			v, flags := candidate.view(t.data.Enemies)
			if flags&1 != 0 {
				continue
			}
			effects := e
			if action == 40 && candidate.Mount != nil {
				candidate = candidate.Mount
				effects = &t.Roster[side][slot%5+5]
			}
			if candidate == d {
				targetSlot = slot
				continue
			}
			c := candidate.Commands[0]
			if slot == excluded || c.Action != action || !capable(&effects.Fields) {
				continue
			}
			if action == 40 {
				if int(c.Target) != target {
					continue
				}
			} else {
				if v.HP <= dv.HP {
					continue
				}
				rate := int32(100)
				if e.Fields[8] != -1 {
					var ok bool
					rate, ok = t.strikeOption(candidate, "SR:", 0)
					if !ok {
						return -1, false
					}
				}
				n, ok := t.draw(0, 100)
				if !ok {
					return -1, false
				}
				if n >= rate {
					continue
				}
			}
			choices[count] = candidate
			count++
		}
		if count != 0 {
			break
		}
	}
	if count == 0 {
		return -1, true
	}
	idx, ok := t.draw(0, int32(count-1))
	if !ok {
		return -1, false
	}
	selected := choices[idx]
	pos := t.positionOf(selected.Number)
	if uint(pos) < 11 {
		t.Roster[side][pos].Fields[8] = int32(targetSlot)
		if selected.Commands[0].Action == 2502 || selected.equipmentFlags()&2 != 0 {
			t.coverPosition = pos
		}
	}
	return pos, true
}
