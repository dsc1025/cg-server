package game

import "fmt"

func (a *BattleActor) modifierRate(base int32) int32 {
	if a.Pet != nil {
		return base
	}
	var flags uint32
	var bonus int32
	for i := 0; i < 8; i++ {
		item := a.battleItem(i)
		if item == nil || !item.Enabled || item.Fields[63] == 0 || item.Fields[45] != 13 {
			continue
		}
		if item.Fields[65] != 0 {
			flags |= 1 << (uint32(item.Fields[46]) & 31)
		}
		if item.Fields[46] == 2 {
			bonus = max(bonus, item.Fields[47])
		}
	}
	if flags&4 == 0 {
		return base
	}
	return 100 - (100-base)*(100-bonus)/100
}

func (e *BattleEntry) applyModifier(a *BattleActor, action, amount, turns int32, self bool) {
	field := 57
	if action >= 67 && action <= 72 {
		field = 54 + int(action-67)/2
	}
	if action == 68 || action == 70 || action == 72 || action == 83 {
		amount = -amount
	}
	if self {
		turns++
	}
	a.ActionFlags |= 0x40000
	e.Fields[46], e.Fields[47], e.Fields[field] = action, turns, amount
}

func (t battleTargets) modifierSkill(pos int) bool {
	_, a := t.actorAt(pos)
	cmd := a.Commands[0]
	v, _ := a.view(t.data.Enemies)
	cost, ok := t.skillCost(a)
	if !ok || v.FP < cost {
		return ok
	}
	opts := supportOptions{t: t, actor: a, tech: inputTech(t.data.Skills, cmd.Tech)}
	if opts.tech != nil {
		targets, valid := t.selectTargets(pos, int(cmd.Target), true)
		if !valid {
			return false
		}
		if len(targets) > 0 && !opts.applyModifiers(pos, targets) {
			return false
		}
	}
	_, ok = t.paySkill(pos)
	return ok
}

func (o *supportOptions) applyModifiers(pos int, targets []int) bool {
	t, a := o.t, o.actor
	var rate, turns, amount int32
	if !t.skillHeader(pos, a) || !o.read("SR:", &rate) || !o.read("AR:", &turns) {
		return false
	}
	rate = a.modifierRate(rate)
	for _, target := range targets {
		e, d := t.actorAt(target)
		if d == nil {
			return false
		}
		draw, ok := t.draw(0, 99)
		if !ok {
			return false
		}
		flags := 0
		if draw < rate {
			flags = 0x80000
			if d.ActionFlags&0x40000 == 0 {
				if !o.interval("D1:", "D2:", &amount) {
					return false
				}
				e.applyModifier(d, a.Commands[0].Action, amount, turns, a.Number == d.Number)
			}
		}
		if !t.Output.Append(fmt.Sprintf("%X|f%X|", target, flags)) {
			return false
		}
	}
	return t.Output.Append("FF|")
}

func (b *BattleRuntime) tickModifier(pos int) bool {
	e, a := b.actorAt(pos)
	if a == nil || pos >= 20 || e.Fields[47] < 1 {
		return true
	}
	e.Fields[47]--
	if e.Fields[47] != 0 {
		return true
	}
	a.ActionFlags &^= 0x40000
	e.Fields[46], e.Fields[47] = -1, -1
	clear(e.Fields[54:58])
	return b.Output.Append(fmt.Sprintf("PUE|%X|", pos))
}
