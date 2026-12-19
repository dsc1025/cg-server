package game

import "fmt"

// The C loop carries both values across all recipients of one sacrifice.
type sacrificeHits struct {
	excess   int32
	severity int
}

func (s *sacrificeHits) hit(t battleTargets, pos, target int, amount int32) bool {
	e, d := t.actorAt(target)
	if d == nil {
		return true
	}
	v, _ := d.view(t.data.Enemies)
	hp := v.HP - amount
	if hp < 0 {
		s.excess = amount - v.HP
		hp = 0
	}
	hp = min(hp, v.MaxHP)
	recordBattleDamage(e, d, hp)
	threshold := float64(v.MaxHP)*1.2 + 20
	if float64(amount) >= threshold {
		s.severity = 2
	} else if s.excess > 0 {
		s.excess += d.overkill
		d.overkill = s.excess
		if float64(s.excess) >= threshold {
			s.severity = 1
		}
	}
	if s.severity != 0 {
		d.overkill = 0
	}
	flags := uint32(1)
	if effects := t.effectsEntry(target); effects != nil && effects.Fields[66] > 0 {
		effects.Fields[66] = 0
		flags |= 0x100000
	}
	if hp < 1 {
		_, source := t.actorAt(pos)
		if source == nil {
			return false
		}
		d.countDeath()
		applied, ok := t.applyInjury(target, pos, s.severity == 0, 0)
		if !ok || !t.physicalDeath(e, d, s.severity) || !t.creditDefeat(source, d, false, s.severity != 0) || !t.deathPenalty(e, d, source, s.severity != 0) {
			return false
		}
		if applied {
			flags |= 0x200000
		}
		flags |= 0x20
		if s.severity != 0 {
			flags |= 0x40
		}
	}
	equipment := d.State != 6 || d.Player != nil || d.Pet != nil
	if equipment {
		wear, ok := t.restoreDurability(pos, target)
		if !ok {
			return false
		}
		flags += wear
	}
	if !t.Output.Append(fmt.Sprintf("%X|f%X|d%X|", target, flags, uint32(amount))) {
		return false
	}
	return !equipment || t.equipmentAftermath(pos, target)
}

func (t battleTargets) randomSacrifice(pos int, heal bool) bool {
	e, a := t.actorAt(pos)
	if a == nil {
		return true
	}
	group := 41 - pos/10
	if heal {
		group = 40 + pos/10
	}
	targets, ok := t.selectTargets(pos, group, false)
	if !ok || !heal && len(targets) == 0 {
		return ok
	}
	if !t.Output.Append(fmt.Sprintf("%X|", pos)) {
		return false
	}
	v, _ := a.view(t.data.Enemies)
	amount := max(1, v.HP/int32(max(1, len(targets))))
	var hits sacrificeHits
	for _, p := range targets {
		if !heal {
			if !hits.hit(t, pos, p, amount) {
				return false
			}
			continue
		}
		entry, d := t.actorAt(p)
		if p == pos || d == nil {
			continue
		}
		view, _ := d.view(t.data.Enemies)
		gain := view.MaxHP - view.HP
		t.directHeal(d, gain)
		if entry.Actor.Mount == d && entry.Actor.Player != nil && d.riding != nil {
			entry.Actor.Player.State.HP = entry.Actor.Player.Status.Values[0]
			d.riding.current[0] = d.riding.limit[0]
		}
		if !t.Output.Append(fmt.Sprintf("%X|f1|d%X|", p, uint32(gain))) {
			return false
		}
	}
	t.directHeal(a, -v.HP)
	if !t.physicalDeath(e, a, 1) {
		return false
	}
	_, ok = t.applyInjury(pos, pos, false, 0)
	return ok && (a.Enemy.Kind != 2 || t.creditDefeat(a, a, false, true))
}
