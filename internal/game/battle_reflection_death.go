package game

func (t battleTargets) reflectionDeath(hit physicalHit, refs []magicReflection, level int32) bool {
	pos := hit.victim
	e, d := t.actorAt(pos)
	severe := hit.severity != 0
	report := func(source int) bool {
		flags := uint32(0x10021)
		if severe {
			flags |= 0x40
		}
		applied, ok := t.applyInjury(pos, source, !severe, level)
		if applied {
			flags |= 0x200000
		}
		return ok && t.writeReflections(source, pos, refs, flags, false)
	}
	if severe {
		d.ActionFlags |= 1
		d.State = 6
		if !report(pos) {
			return false
		}
	}
	if t.selection != nil {
		selectionIndex(t.selection, 21)
		if len(refs) > 1 {
			i := selectionIndex(t.selection, uint32(len(refs)))
			if uint(refs[i].position) < 20 {
				refs[0].position, refs[i].position = refs[i].position, refs[0].position
			}
		}
	}
	last := pos
	if t.AccountingMode == 1 {
		positions := make([]int, min(10, len(refs)))
		for i := range positions {
			positions[i] = refs[i].position
		}
		if !t.specialDeaths(positions) {
			return false
		}
	} else {
		for i, ref := range refs {
			last = ref.position
			_, a := t.actorAt(last)
			d.countDeath()
			if d.Enemy.Kind == 2 && a.Enemy.Kind != 2 && a != d {
				t.grantKillCredit(a, *d.experienceValue()/int32(len(refs)), true)
				if i == 0 && !t.collectLoot(d.Spawn, true) {
					return false
				}
			}
		}
	}
	_, source := t.actorAt(last)
	if !t.physicalDeath(e, d, hit.severity) || !severe && !report(last) {
		return false
	}
	return t.creditDefeat(source, d, false, severe) && t.deathPenalty(e, d, source, severe)
}
