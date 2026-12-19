package game

import (
	"fmt"
	"strings"
)

// Aid and sacrifice update the recipient without splitting riding resources.
func (t battleTargets) directHeal(a *BattleActor, amount int32) {
	v, _ := a.view(t.data.Enemies)
	hp := min(v.MaxHP, v.HP+amount)
	switch {
	case a.Player != nil:
		a.Player.State.HP = hp
	case a.Pet != nil:
		a.Pet.Fields[9] = hp
	default:
		a.Enemy.HP = hp
	}
}

func (t battleTargets) sacrificeSkill(pos int) bool {
	e, a := t.actorAt(pos)
	cmd := a.Commands[0]
	v, _ := a.view(t.data.Enemies)
	cost, ok := t.skillCost(a)
	if !ok || v.FP < cost {
		return ok
	}
	group := 40
	if pos > 9 {
		group = 41
	}
	if cmd.Action != 79 {
		group ^= 1
	}
	targets, ok := t.selectTargets(pos, group, false)
	if !ok || len(targets) == 0 {
		return ok
	}
	if !t.skillHeader(pos, a) {
		return false
	}
	var mode int32
	opts := supportOptions{t: t, actor: a, tech: inputTech(t.data.Skills, cmd.Tech)}
	if cmd.Action == 82 {
		if opts.tech == nil {
			return true
		}
		if _, raw, found := strings.Cut(opts.tech.Text[2], "MD:"); found {
			fmt.Sscanf(raw, "%d", &mode)
		}
	} else if _, ok = t.strikeOption(a, "SR:", 1); !ok {
		return false
	}
	count := int32(0)
	for _, target := range targets {
		if cmd.Action != 79 || target != pos {
			count++
		}
	}
	amount := max(1, v.HP/max(1, count))
	if cmd.Action == 82 {
		amount = 0
	}
	var hits sacrificeHits
	for _, target := range targets {
		if cmd.Action == 79 && target == pos {
			continue
		}
		_, d := t.actorAt(target)
		if d == nil {
			continue
		}
		if cmd.Action != 79 {
			if cmd.Action == 82 {
				if !opts.interval("D1:", "D2:", &amount) {
					return false
				}
				if mode == 1 || mode == 2 {
					view, _ := d.view(t.data.Enemies)
					hp := view.HP
					if mode == 2 {
						hp = view.MaxHP
					}
					amount = damageInt(float64(hp) * (float64(amount) / 100000))
				}
			}
			if !hits.hit(t, pos, target, amount) {
				return false
			}
			continue
		}
		t.directHeal(d, amount)
		if !t.Output.Append(fmt.Sprintf("%X|f1|d%X|", target, uint32(amount))) {
			return false
		}
	}
	if _, ok = t.paySkill(pos); !ok {
		return false
	}
	if cmd.Action == 82 {
		return t.Output.Append("FF|")
	}
	t.directHeal(a, -v.HP)
	return t.sacrificeDeath(pos, e, a) && t.Output.Append("FF|")
}

func (t battleTargets) sacrificeDeath(pos int, e *BattleEntry, a *BattleActor) bool {
	if !t.physicalDeath(e, a, 1) {
		return false
	}
	_, ok := t.applyInjury(pos, pos, false, 0)
	return ok && t.creditDefeat(a, a, false, true) && t.deathPenalty(e, a, a, true)
}
