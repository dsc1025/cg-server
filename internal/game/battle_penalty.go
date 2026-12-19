package game

import "strings"

func (t battleTargets) settleStrike(pos int, result strikeResult, hit physicalHit, counter bool, flags *uint32) bool {
	source := pos
	if hit.victim == pos {
		source = result.target
	}
	return t.criticalInjury(pos, result, hit, counter, flags) && t.settleDeath(source, hit, flags)
}

func (t battleTargets) deathPenalty(e *BattleEntry, d, a *BattleActor, severe bool) bool {
	if d != a && d.Player != nil {
		t.changeFame(d, -10)
	}
	if t.Type == 2 || !severe && t.Type != 1 {
		return true
	}
	if severe && e.Actor.Mount == d {
		d = &e.Actor
	}
	source, _ := a.view(t.data.Enemies)
	penalize := a.ActionFlags&0x8000 == 0
	if d.Pet != nil {
		owner := t.Entry(d.Owner)
		if owner == nil || owner.Actor.Player == nil {
			return false
		}
		state := &owner.Actor.Player.State
		if source.Kind == 2 || penalize {
			loss := int32(-500)
			if severe {
				loss *= 2
			}
			if state.Level <= 10 {
				loss /= 2
			}
			if !t.adjustLoyalty(d, loss) {
				return false
			}
		}
		state.DeadPetCount++
		if penalize && a.Player != nil {
			a.Player.State.Charm = max(0, a.Player.State.Charm)
		}
		return true
	}
	if d.Player == nil {
		return true
	}
	l := d.Player
	state := &l.State
	if penalize {
		charm, loss := int32(2), int32(-100)
		if severe {
			charm, loss = 5, -1000
		}
		state.Charm = max(0, state.Charm-charm)
		if state.Level <= 10 {
			loss /= 2
		}
		if slot := int(state.DefaultPet); uint(slot) < 5 && l.Pets[slot] != nil {
			if !t.adjustLoyalty(&BattleActor{Owner: d.Number, Pet: l.Pets[slot]}, loss) {
				return false
			}
		}
	}
	if source.Kind != 2 || state.Level <= 9 {
		return true
	}
	protected, ok := t.soulProtected(d)
	if !ok || protected || d.ActionFlags&0x100 != 0 {
		return ok
	}
	if !severe {
		d.ActionFlags |= 0x4000
	}
	if state.Penalty >= 5 {
		state.Penalty = 5
		if !severe {
			d.ActionFlags |= 0x800
		}
		return true
	}
	state.Penalty++
	name := state.Name
	if !t.Deferred.Append("CHT|14|4|3|60|" + strings.Replace(t.notices.Messages[738], "%s", name[:min(32, len(name))], 1)) {
		return false
	}
	if recalc := t.notices.Recalculate; recalc != nil && !recalc(d) {
		return false
	}
	if !severe && a.ActionFlags&1 != 0 {
		return true
	}
	return t.equipmentSnapshot(d)
}

func (t battleTargets) settleDeath(source int, hit physicalHit, flags *uint32) bool {
	e, d := t.actorAt(hit.victim)
	_, a := t.actorAt(source)
	if d == nil || a == nil {
		return false
	}
	v, dead := d.view(t.data.Enemies)
	if v.HP > 0 {
		return true
	}
	*flags |= 0x20
	if hit.severity != 0 {
		*flags |= 0x40
	}
	if dead&1 != 0 {
		return true
	}
	if !t.accountDeath(d, []int{source}, false, hit.severity != 0) {
		return false
	}
	applied, ok := t.applyInjury(hit.victim, source, hit.severity == 0, 0)
	if !ok {
		return false
	}
	if applied {
		*flags |= 0x200000
	}
	return t.physicalDeath(e, d, hit.severity) && t.deathPenalty(e, d, a, hit.severity != 0)
}
