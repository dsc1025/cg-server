package game

import (
	"fmt"
	"strings"
)

func (t battleTargets) reviveAmount(target int, v BattleView, mode, base, bonus int32) (int32, bool) {
	value := bonus
	switch mode {
	case 1, 2:
		hp := v.HP
		if mode == 2 {
			hp = v.MaxHP
		}
		value += damageInt(float64(hp) * 1e-5 * float64(base))
	case 3:
		value += damageInt(t.effectiveRecovery(target) * .01 * float64(base))
	default:
		if base == 0 {
			if bonus == 0 {
				value = v.MaxHP
			}
		} else {
			n, ok := t.draw(damageInt(float64(base)*.9), damageInt(float64(base)*1.1))
			if !ok {
				return 0, false
			}
			value += n
		}
	}
	return v.HP + max(1, value), true
}

func (t battleTargets) restoreSoul(a *BattleActor) bool {
	if a.Player == nil || a.ActionFlags&0x1000 != 0 {
		return true
	}
	state := &a.Player.State
	pending := a.ActionFlags&0x4000 != 0
	a.ActionFlags &^= 0x4000
	if state.Penalty <= 0 || !pending {
		return true
	}
	if a.ActionFlags&0x800 != 0 {
		state.Penalty = 5
		return true
	}
	state.Penalty--
	name := state.Name[:min(32, len(state.Name))]
	return t.Deferred.Append("CHT|14|4|3|0|" + strings.Replace(t.notices.Messages[739], "%s", name, 1))
}

func (t battleTargets) reviveOne(caster *BattleActor, target int, mode, base, bonus int32) bool {
	_, a := t.actorAt(target)
	if a == nil {
		return true
	}
	v, flags := a.view(t.data.Enemies)
	if flags&1 == 0 {
		return t.Output.Append(fmt.Sprintf("%X|f0|0|", target))
	}
	display, ok := t.reviveAmount(target, v, mode, base, bonus)
	if !ok {
		return false
	}
	hp := min(display, v.MaxHP)
	switch {
	case a.Player != nil:
		a.Player.State.HP = hp
		a.Player.State.DataFlags1 &^= 1
	case a.Pet != nil:
		a.Pet.Fields[9] = hp
		a.Pet.Flags &^= 1
	default:
		a.Enemy.HP = hp
		a.Flags &^= 1
	}
	random := caster.Commands[0].Action == 66
	if !random && t.notices.Revived != nil {
		t.notices.Revived(v.Name[:min(32, len(v.Name))])
	}
	if !t.restoreSoul(a) || !t.Output.Append(fmt.Sprintf("%X|f80000|%X|", target, uint32(display))) {
		return false
	}
	if a.Pet != nil && t.Type == 1 {
		if !random && !t.adjustLoyalty(a, 100) {
			return false
		}
		if caster.Player != nil {
			caster.Player.State.HelpPoint++
			caster.Player.State.ResurrectPetCount++
		} else if caster.Pet != nil {
			caster.Pet.Fields[66]++
		}
	}
	return true
}

func (t battleTargets) reviveSkill(pos int) bool {
	_, a := t.actorAt(pos)
	v, _ := a.view(t.data.Enemies)
	cost, ok := t.skillCost(a)
	if !ok || v.FP < cost {
		return ok
	}
	cmd := a.Commands[0]
	tech := inputTech(t.data.Skills, cmd.Tech)
	if tech == nil {
		return false
	}
	base, ok := t.strikeOption(a, "AR:", 0)
	if !ok {
		return false
	}
	mode := int32(-1)
	if _, raw, found := strings.Cut(tech.Text[2], "MD:"); found {
		fmt.Sscanf(raw, "%d", &mode)
	}
	bonus, ok := t.magicOption(a, "AF:", 0)
	if !ok {
		return false
	}
	positions := &t.revivedPositions
	count, ok := t.reviveTargets(pos, int(cmd.Target), positions)
	if !ok || positions[0] < 0 {
		return ok
	}
	if !t.skillHeader(pos, a) {
		return false
	}
	if t.MagicFlags&16 != 0 && t.MagicDuration > 0 {
		return t.blockedSpell(v.Name)
	}
	t.skillFame(a, 60, 10)
	for _, target := range positions[:count] {
		if uint(target) >= 20 {
			break
		}
		if !t.reviveOne(a, target, mode, base, bonus) {
			return false
		}
	}
	_, ok = t.paySkill(pos)
	return ok && t.Output.Append("FF|")
}
