package game

import "github.com/dsc1025/cg-server/internal/resource"

func (t battleTargets) sealSlots(a *BattleActor) []int32 {
	if a.Player != nil {
		ids := make([]int32, len(a.Player.Skills))
		for i, s := range a.Player.Skills {
			ids[i] = s.ID
		}
		return ids
	}
	if a.Pet == nil {
		return nil
	}
	ids := make([]int32, 10)
	for i, id := range a.Pet.Skills {
		ids[i] = -1
		if tech := inputTech(t.data.Skills, id); tech != nil {
			ids[i] = tech.Fields[2]
		}
	}
	return ids
}

func (t battleTargets) selectSeal(a *BattleActor, ids []int32) (uint32, bool) {
	if a.Player == nil && a.Pet == nil {
		if t.data.Enemies == nil {
			return 0, false
		}
		ai, ok := t.data.Enemies.AI[a.AI]
		if !ok {
			return 0, false
		}
		var slots []int
		for i, rule := range ai {
			if rule.Condition != -1 {
				slots = append(slots, i+1)
			}
		}
		if len(slots) == 0 {
			return 0, true
		}
		n, valid := t.draw(1, 20)
		if !valid {
			return 0, false
		}
		return uint32(slots[(int(n)-1)%len(slots)]), true
	}
	skills := t.data.Skills
	if skills == nil {
		return 0, false
	}
	eligible := make([]bool, len(ids))
	count := 0
	for i, id := range ids {
		if id == -1 || a.Player != nil && (id == 73 || id == 74) {
			continue
		}
		idx, found := skills.SkillIndex[id]
		if !found {
			continue
		}
		if idx < 0 || idx >= len(skills.Skills) {
			return 0, false
		}
		if skills.Skills[idx].Fields[2]&^2 == 1 {
			eligible[i] = true
			count++
		}
	}
	if count == 0 {
		return 0, true
	}
	remaining := max(1, count/2)
	n, ok := t.draw(1, 20)
	if !ok {
		return 0, false
	}
	var mask uint32
	for step := 0; step < 301; step++ {
		i := step % len(ids)
		bit := uint32(1) << (i & 31)
		if !eligible[i] || mask&bit != 0 {
			continue
		}
		n--
		if n != 0 {
			continue
		}
		mask |= bit
		n, ok = t.draw(1, 20)
		if !ok {
			return 0, false
		}
		remaining--
		if remaining == 0 {
			break
		}
	}
	return mask, true
}

func (t battleTargets) sealTarget(target int, duration int32, random bool) (bool, bool) {
	e, a := t.actorAt(target)
	if a == nil || random && e.Actor.Number != a.Number {
		return false, true
	}
	ids := t.sealSlots(a)
	mask, ok := t.selectSeal(a, ids)
	if !ok || mask == 0 {
		return false, ok
	}
	if random {
		if _, valid := t.draw(0, 99); !valid {
			return false, false
		}
	}
	t.effectsEntry(target).Fields[70] = int32(mask)
	e.Fields[6] = duration
	return true, t.cancelSealed(target, a, ids, mask, random)
}

func (t battleTargets) cancelSealed(target int, a *BattleActor, ids []int32, mask uint32, random bool) bool {
	cmd := &a.Commands[0]
	current := int32(-1)
	if tech := inputTech(t.data.Skills, cmd.Tech); tech != nil {
		current = tech.Fields[2]
	}
	for i, id := range ids {
		if mask&(1<<(i&31)) == 0 || id != current {
			continue
		}
		if random && a.Player != nil && current == 98 {
			if _, valid := t.paySkill(target); !valid {
				return false
			}
		}
		*cmd = resource.Command{Action: 0, Tech: -1, Target: -1}
		break
	}
	return true
}
