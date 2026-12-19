package game

import "fmt"

func (t battleTargets) levelRate(rate, source int32, d *BattleActor) int32 {
	v, _ := d.view(t.data.Enemies)
	if v.Kind == 2 && d.creditTag != 0 {
		return 0
	}
	if source >= v.Level {
		return rate + int32((uint32(source)-uint32(v.Level))/10)
	}
	return rate + source - v.Level
}

func (t battleTargets) chanceSkill(pos int) bool {
	_, a := t.actorAt(pos)
	cmd := &a.Commands[0]
	v, _ := a.view(t.data.Enemies)
	mark := cmd.Action == 39
	if !mark {
		cost, ok := t.skillCost(a)
		if !ok || cost > v.FP || uint32(cmd.Target) >= 20 {
			return ok
		}
	}
	_, d := t.actorAt(int(cmd.Target))
	if d == nil {
		p, ok := t.retarget(pos, int(cmd.Target))
		if !ok {
			return false
		}
		cmd.Target = int32(p)
		_, d = t.actorAt(p)
		if d == nil {
			return true
		}
	}
	if mark {
		cost, ok := t.skillCost(a)
		if !ok || cost > v.FP {
			return ok
		}
	}
	o := supportOptions{t: t, actor: a, tech: inputTech(t.data.Skills, cmd.Tech)}
	if o.tech == nil && !mark {
		return true
	}
	var rate int32
	if o.tech != nil && !o.read("SR:", &rate) {
		return false
	}
	format := "d%X|%X|FF|"
	if mark {
		rate = t.levelRate(rate, v.Level, d)
		format = "d%X|f%X|FF|"
	}
	if !t.skillHeader(pos, a) {
		return false
	}
	draw, ok := t.draw(0, 99)
	if !ok {
		return false
	}
	flags := 0
	if draw < rate {
		flags = 0x80000
		if mark {
			if e := t.effectsEntry(int(cmd.Target)); e != nil {
				e.Fields[58] = 1
			}
		}
	}
	if !t.Output.Append(fmt.Sprintf(format, cmd.Target, flags)) {
		return false
	}
	if !mark {
		_, ok = t.paySkill(pos)
	}
	return ok
}
