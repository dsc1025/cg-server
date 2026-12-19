package game

import "fmt"

func (t battleTargets) combinedAttack(index, pos int, r BattleRules) (int, bool) {
	entry, a := t.actorAt(pos)
	target := int(a.Commands[0].Target)
	group := t.Order[index].Combination
	members := []int{pos}
	next := index + 1
	for ; next < len(t.Order) && t.Order[next].Combination == group; next++ {
		step := t.Order[next]
		p := t.positionOf(step.Number)
		_, other := t.actorAt(p)
		if other == nil || other.State == 0 || other.State == 6 {
			continue
		}
		ready, valid := t.tickStatus(p, r)
		if !valid {
			return next, false
		}
		if !ready && !t.flush() {
			break
		}
		v, _ := other.view(t.data.Enemies)
		f := &t.effectsEntry(p).Fields
		if v.HP < 1 || f[66] > 0 || f[67] > 0 {
			continue
		}
		if p == target {
			other.Commands[0].Action = 4
			continue
		}
		if len(members) >= 10 {
			return next, false
		}
		members = append(members, p)
		t.modifierPositions = append(t.modifierPositions, p)
	}
	if len(members) == 1 || pos == target || !t.available(target) {
		if pos == target || !t.available(target) {
			replacement, ok := t.retarget(pos, target)
			if !ok || replacement < 0 {
				return index + 1, ok
			}
			a.Commands[0].Target = int32(replacement)
		}
		a.Commands[0].Action = 4
		return index + 1, t.normalAttack(pos, r)
	}
	if _, ok := t.draw(0, int32(len(members)-1)); !ok {
		return next, false
	}
	if !t.Output.Append(fmt.Sprintf("CMB|d%X|", target)) {
		return next, false
	}
	s := strikeContext{battleTargets: t, rules: r, factor: 1, secondary: entry.secondaryFactor()}
	var state combinationDamage
	maxLevel := int32(1)
	side := 0
	for i, p := range members {
		last := i == len(members)-1
		_, def := t.actorAt(target)
		previous := def.LastTarget
		result, ok := s.strike(p, target, 11, -2, false)
		def.LastTarget = previous
		if !ok {
			return next, false
		}
		if e := t.AtPosition(p); e.Actor.Mount == nil {
			result.damage = e.modifiedDamage(result.damage)
		}
		hit, ok := t.combinationHit(p, target, result.damage, len(members), r.ComboRate, last, &state)
		if !ok {
			return next, false
		}
		if hit.effect == 0x2000 {
			t.HitCounts[p]++
		}
		flags := hit.effect | 1
		if result.outcome == 1 {
			flags = hit.effect | 2
		}
		if f := &t.effectsEntry(target).Fields; f[66] > 0 && hit.wear && hit.effect != 0x2000 {
			f[66] = 0
			flags |= 0x100000
		}
		ve, victim := t.actorAt(hit.victim)
		_, participant := t.actorAt(p)
		source, _ := participant.view(t.data.Enemies)
		maxLevel = max(maxLevel, source.Level)
		if !t.criticalInjury(hit.source, result, physicalHit{victim: hit.victim, flags: int32(hit.effect)}, true, &flags) {
			return next, false
		}
		if victim.Commands[0].Action == 1 {
			flags |= 4
		}
		v, _ := victim.view(t.data.Enemies)
		if v.HP < 1 {
			forced := victim.ActionFlags&0x40 != 0
			if !forced && v.Kind == 2 && flags&2 != 0 {
				n, ok := t.draw(1, 100)
				if !ok {
					return next, false
				}
				forced = n < 50
			}
			if last {
				applied, ok := t.applyInjury(hit.victim, hit.source, false, maxLevel)
				if !ok {
					return next, false
				}
				if applied {
					flags |= 0x200000
				}
			}
			if forced {
				state.severity = 1
			}
			flags |= 0x20
			if state.severity != 0 {
				flags |= 0x40
			}
		}
		if hit.wear {
			wear, ok := t.restoreDurability(hit.source, hit.victim)
			if !ok {
				return next, false
			}
			flags |= wear
		}
		if !t.Output.Append(fmt.Sprintf("a%X|f%X|d%X|", p, flags, uint32(hit.amount))) {
			return next, false
		}
		if !t.equipmentAftermath(hit.source, hit.victim) {
			return next, false
		}
		if hit.victim >= 10 {
			side = 1
		}
		if state.severity != 0 {
			if side == 1 && hit.victim < 10 {
				t.Roster[0][hit.victim+1].Fields[39] |= 1
			} else {
				t.Roster[side][hit.victim%10].Fields[3] |= 1
			}
		}
		if v.HP < 1 && (last || hit.effect == 0x2000) {
			if _, dead := victim.view(t.data.Enemies); dead&1 != 0 {
				continue
			}
			participants, attacker := members, victim
			reflected := hit.effect == 0x2000
			if reflected {
				participants = []int{hit.source}
				_, attacker = t.actorAt(hit.source)
			} else {
				victim.State = 6
			}
			if !t.accountDeath(victim, participants, !reflected, state.severity != 0) {
				return next, false
			}
			if reflected {
				if _, ok := t.applyInjury(hit.victim, hit.source, false, 0); !ok {
					return next, false
				}
			}
			if !t.physicalDeath(ve, victim, state.severity) || !t.deathPenalty(ve, victim, attacker, state.severity != 0) {
				return next, false
			}
		}
	}
	if !t.Output.Append("FF|") {
		return next, false
	}
	for i := index + 1; i < next; i++ {
		p := t.positionOf(t.Order[i].Number)
		_, actor := t.actorAt(p)
		if actor == nil || actor.State == 0 || actor.State == 6 || actor.Commands[1].Action == -1 || actor.Pet != nil && t.Entry(actor.Number) != nil && actor.Commands[0].Action != 2507 {
			continue
		}
		if t.remaining(1) == 0 {
			if !t.Output.Append(fmt.Sprintf("ACT|%X|", p)) {
				return next, false
			}
		} else if !t.promote(i, p, actor, t.data, true) {
			return next, false
		}
	}
	return next, true
}
