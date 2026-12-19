package game

import (
	"fmt"
	"strings"

	"github.com/dsc1025/cg-server/internal/resource"
)

func (a *BattleActor) injuryValue() *int32 {
	if a.Player != nil {
		return &a.Player.State.Injury
	}
	if a.Pet != nil {
		return &a.Pet.Fields[38]
	}
	return &a.injury
}

func (t battleTargets) surgery(a *BattleActor, band int, success bool, amount int32) (uint32, bool) {
	injury := a.injuryValue()
	if success {
		*injury = max(0, *injury-amount)
		a.injuryDirty = true
		return 0x80000, true
	}
	draw, ok := t.draw(1, 100)
	if !ok {
		return 0, false
	}
	var flags uint32
	if draw < 2 {
		*injury += 25
		a.injuryDirty = true
		flags = 0x200000
	}
	*injury = max(0, min(100, *injury))
	if draw < 2 && a.Player != nil && band == 4 && a.Player.State.Level > 9 && a.Player.State.Penalty < 5 {
		soul, valid := t.draw(1, 100)
		if !valid {
			return 0, false
		}
		if soul < 50 {
			a.Player.State.Penalty++
			flags |= 2
		}
	}
	return flags, true
}

func (t battleTargets) aidOption(a *BattleActor, tech *resource.Tech, key string) (int32, bool) {
	_, raw, found := strings.Cut(tech.Text[2], key)
	var n int32
	if !found {
		return -1, true
	}
	if _, err := fmt.Sscanf(raw, "%d", &n); err != nil || n < 0 {
		return -1, true
	}
	return t.skillOption(a, t.data, tech, key, n)
}

func (t battleTargets) aidSkill(pos int, rules BattleRules) bool {
	_, a := t.actorAt(pos)
	l := a.Player
	cmd := &a.Commands[0]
	if l == nil || uint32(cmd.Target) >= 20 {
		return true
	}
	target := int(cmd.Target)
	_, d := t.actorAt(target)
	if d == nil {
		next, ok := t.retarget(pos, target)
		if !ok {
			return false
		}
		cmd.Target = int32(next)
		target = next
		_, d = t.actorAt(target)
		if d == nil {
			return true
		}
	}
	cost, ok := t.skillCost(a)
	if !ok || l.State.ForcePoint < cost {
		return ok
	}
	tech := inputTech(t.data.Skills, cmd.Tech)
	if tech == nil {
		return true
	}
	slot := -1
	for i, skill := range l.Skills {
		if int32(i) >= l.State.HaveSkillLimit {
			break
		}
		for _, id := range skill.Techs {
			if id == cmd.Tech {
				slot = i
				break
			}
			if id == -1 {
				break
			}
		}
	}
	band := 0
	jobs, item := rules.Nurses, int32(0x4745)
	if cmd.Action == 31 {
		slot = max(0, slot)
		band = surgeryBand(*d.injuryValue())
		jobs, item = rules.Doctors, 0x4746
	} else if slot < 0 {
		return true
	}
	category := aidCategory(l, jobs, item)
	key := [3]string{"RN", "RD", "RP"}[category]
	if band != 0 {
		key += fmt.Sprint(band)
	}
	option, ok := t.aidOption(a, tech, key+":")
	if !ok {
		return false
	}
	var sequence int32
	if slot < len(l.Skills) {
		sequence = l.Skills[slot].Sequence
	}
	grade, power, intelligence := tech.Fields[3], l.State.Power, l.State.Intelligence
	rate, ok := aidRate(category, band, grade, option, sequence, power, intelligence)
	if !ok || !t.skillHeader(pos, a) {
		return false
	}
	draw, ok := t.draw(1, 10000)
	if !ok {
		return false
	}
	success := draw < rate
	var amount int32
	var flags uint32
	if success {
		option, ok = t.aidOption(a, tech, "AR:")
		if !ok {
			return false
		}
		amount, ok = aidAmount(band, grade, option, power, intelligence)
		if !ok {
			return false
		}
	}
	if band != 0 {
		flags, ok = t.surgery(d, band, success, amount)
		if !ok || !t.Output.Append(fmt.Sprintf("d%X|%X|FF|", target, flags)) {
			return false
		}
	} else {
		if success {
			t.directHeal(d, amount)
			flags = 0x80000
		}
		if !t.Output.Append(fmt.Sprintf("d%X|%X|%X|FF|", target, flags, uint32(amount))) {
			return false
		}
	}
	_, ok = t.paySkill(pos)
	return ok
}
