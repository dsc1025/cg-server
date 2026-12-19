package game

import "fmt"

func fieldFlags(effect, override int32) uint32 {
	if override >= 0 {
		return uint32(override)
	}
	if effect >= 50 && effect <= 53 {
		return 1 << (effect - 50)
	}
	if effect == 88 {
		return 16
	}
	return 0
}

func (t battleTargets) fieldSkill(pos int) bool {
	_, a := t.actorAt(pos)
	cmd := a.Commands[0]
	v, _ := a.view(t.data.Enemies)
	cost, ok := t.skillCost(a)
	if !ok || cost > v.FP {
		return ok
	}
	o := supportOptions{t: t, actor: a, tech: inputTech(t.data.Skills, cmd.Tech)}
	if cmd.Action == 59 {
		targets, valid := t.selectTargets(pos, int(cmd.Target), false)
		if !valid || len(targets) > 0 && !t.reverseField(pos, targets, o, v.Name) {
			return false
		}
	} else {
		if o.tech == nil {
			return true
		}
		turns, rate := int32(1), int32(0)
		if !o.interval("AN:", "AM:", &turns) {
			return false
		}
		o.parsed = 0
		if !o.read("AR:", &rate) || !t.skillHeader(pos, a) {
			return false
		}
		if t.MagicFlags&16 != 0 && t.MagicDuration > 0 {
			return t.blockedSpell(v.Name)
		}
		if !t.Output.Append("0|") {
			return false
		}
		if turns != 0 {
			turns++
		}
		t.MagicDuration, t.FieldRate = turns, rate
		override, valid := t.magicOption(a, "MD:", -1)
		if !valid {
			return false
		}
		effect, valid := t.magicOption(a, "SK:", -1)
		if !valid {
			return false
		}
		if effect < 0 {
			effect = o.tech.Fields[2]
		}
		t.MagicFlags = fieldFlags(effect, override)
	}
	_, ok = t.paySkill(pos)
	return ok
}

func (t battleTargets) reverseField(pos int, targets []int, o supportOptions, name string) bool {
	a := o.actor
	if !t.skillHeader(pos, a) {
		return false
	}
	if t.MagicFlags&16 != 0 && t.MagicDuration > 0 {
		return t.blockedSpell(name)
	}
	rate, ok := t.strikeOption(a, "SR:", 1)
	turns := int32(1)
	if !ok || o.tech != nil && !o.interval("AN:", "AM:", &turns) || t.selection == nil {
		return false
	}
	// Each target rolls separately but the reverse flag belongs to the caster.
	for _, p := range targets {
		flags := 0
		if int32(selectionIndex(t.selection, 100)) < rate {
			a.ActionFlags ^= 4
			duration, id := turns, int32(721)
			if a.ActionFlags&4 == 0 {
				duration, id = 0, 722
			}
			if e := t.effectsEntry(pos); e != nil {
				e.Fields[72] = duration
			}
			if t.notices.Reverse != nil {
				t.notices.Reverse(id, name[:min(len(name), 32)])
			}
			flags = 0x80000
		}
		if !t.Output.Append(fmt.Sprintf("%X|f%X|", p, flags)) {
			return false
		}
	}
	return t.Output.Append("FF|")
}
