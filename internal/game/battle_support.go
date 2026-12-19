package game

import (
	"fmt"
	"strings"

	"github.com/dsc1025/cg-server/internal/resource"
)

type supportOptions struct {
	t      battleTargets
	actor  *BattleActor
	tech   *resource.Tech
	parsed int32
}

func (o *supportOptions) read(key string, value *int32) bool {
	_, raw, found := strings.Cut(o.tech.Text[2], key)
	if !found {
		return true
	}
	fmt.Sscanf(raw, "%d", &o.parsed)
	n, ok := o.t.skillOption(o.actor, o.t.data, o.tech, key, o.parsed)
	o.parsed, *value = n, n
	return ok
}

func (o *supportOptions) interval(first, last string, value *int32) bool {
	if !o.read(first, value) {
		return false
	}
	if !strings.Contains(o.tech.Text[2], last) {
		return true
	}
	end := *value
	if !o.read(last, &end) {
		return false
	}
	n, ok := o.t.draw(*value, end)
	*value = n
	return ok
}

func (t battleTargets) supportSkill(pos int) bool {
	_, a := t.actorAt(pos)
	cmd := a.Commands[0]
	charged, ok := t.chargeSkill(pos)
	if !ok || !charged {
		return ok
	}
	targets, ok := t.selectTargets(pos, int(cmd.Target), cmd.Action != 57)
	if !ok || len(targets) == 0 {
		return ok
	}
	if !t.skillHeader(pos, a) {
		return false
	}
	if t.MagicFlags&16 != 0 && t.MagicDuration > 0 {
		v, _ := a.view(t.data.Enemies)
		return t.blockedSpell(v.Name)
	}
	t.skillFame(a, 130, 10)
	opts := supportOptions{t: t, actor: a, tech: inputTech(t.data.Skills, cmd.Tech)}
	if opts.tech == nil {
		return false
	}
	duration, param := int32(1), int32(1)
	var flags uint32
	for _, target := range targets {
		entry, d := t.actorAt(target)
		if d == nil {
			continue
		}
		e := t.effectsEntry(target)
		if cmd.Action == 57 {
			if d.Enemy.Kind == 70 {
				break
			}
			flags = 0
			if e.Fields[71] < 1 {
				flags = 0x80000
			}
		}
		if d.TypeState == 2 {
			flags = 0x10000000
		}
		if !t.Output.Append(fmt.Sprintf("%X|f%X|", target, flags)) {
			return false
		}
		if cmd.Action == 57 {
			if flags != 0x80000 {
				continue
			}
			if !opts.read("RR:", &duration) {
				return false
			}
			param = duration
			if !opts.read("CH:", &param) {
				return false
			}
			entry.Fields[5] = cmd.Tech%10*10000 + duration
			e.Fields[71] = param
			duration = param
			continue
		}
		if flags != 0 || max(e.Fields[59], e.Fields[60], e.Fields[61], e.Fields[62], e.Fields[63], e.Fields[64]) > 0 {
			continue
		}
		if !opts.interval("D1:", "D2:", &duration) {
			return false
		}
		if cmd.Action == 53 || cmd.Action == 56 {
			if !opts.read("CH:", &param) {
				return false
			}
		} else if !opts.interval("RS:", "RE:", &param) {
			return false
		}
		field := [6]int{60, 59, 61, 62, 63, 64}[cmd.Action-51]
		e.Fields[field] = duration
		entry.Fields[7] = param
	}
	return t.Output.Append("FF|")
}

func (t battleTargets) tickProtection(pos int) bool {
	entry, _ := t.actorAt(pos)
	e := t.effectsEntry(pos)
	for i := 59; i <= 64; i++ {
		if e.Fields[i] > 0 {
			e.Fields[i]--
		}
	}
	if e.Fields[71] <= 0 {
		return true
	}
	e.Fields[71]--
	param := entry.Fields[5]
	factor := max(1, param%10000)
	amount := speedInt(float32(t.effectiveRecovery(pos)*.01) * float32(factor))
	t.healHP(pos, amount)
	return t.Output.Append(fmt.Sprintf("PSN|1|t%d|a%X|f0|d%X|", param/10000, pos, uint32(speedInt(float32(amount)))))
}
