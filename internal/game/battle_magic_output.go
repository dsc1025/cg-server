package game

import "fmt"

type magicReflection struct {
	position int
	amount   int32
	effect   uint32
}

func (t battleTargets) writeMagic(source, victim, pos int, flags uint32, amount int32, wear, merge bool) bool {
	if wear {
		durability, ok := t.restoreDurability(source, victim)
		if !ok {
			return false
		}
		if merge {
			flags |= durability
		} else {
			flags += durability
		}
	}
	if !t.Output.Append(fmt.Sprintf("%X|f%X|d%X|", pos, flags, uint32(amount))) {
		return false
	}
	return !wear || t.equipmentAftermath(source, victim)
}

func (t battleTargets) magicTarget(pos, target int, damage magicDamage, missile, combined bool, reflections *[]magicReflection) bool {
	hit, ok := t.magicHit(pos, target, damage.amount, missile, combined)
	if !ok {
		return false
	}
	effect := uint32(hit.flags)
	reflected := effect == 0x10000 || effect == 0x2000
	if reflected && (missile || !combined) && target >= 0 && target < 20 {
		t.HitCounts[target]++
	}
	if reflected && (missile || combined) {
		*reflections = append(*reflections, magicReflection{target, hit.amount, effect})
		return true
	}
	flags := effect | 1
	if damage.critical {
		flags |= 2
	}
	_, actor := t.actorAt(pos)
	if actor.Player != nil {
		a, _ := t.damageView(pos, t.data.Enemies)
		d, _ := t.damageView(target, t.data.Enemies)
		bonus := strikeTribeRate(a, d, actor.Player, t.data) - tribeRate(a.tribe, d.effectiveTribe)
		if bonus > 0 {
			flags |= 0x40000000
		} else if bonus < 0 {
			flags |= 0x80000000
		}
	}
	source := pos
	if reflected {
		source = target
		hit.severity = 0
	}
	if effect&0x30000000 != 0 {
		hit.amount = 0
	} else if !missile && hit.amount < 0 {
		hit.amount = -hit.amount
	}
	normal := effect&0x3007e000 == 0
	if normal {
		e := t.effectsEntry(target)
		if e.Fields[66] > 0 {
			e.Fields[66] = 0
			flags |= 0x100000
		}
	}
	if normal || !missile {
		if !t.settleDeath(source, hit, &flags) {
			return false
		}
	}
	return t.writeMagic(source, hit.victim, target, flags, hit.amount, normal || reflected, false)
}

func (t battleTargets) replayMagic(pos int, refs []magicReflection, missile bool) bool {
	if len(refs) == 0 {
		return true
	}
	_, actor := t.actorAt(pos)
	v, ok := t.damageView(pos, t.data.Enemies)
	if !ok {
		return false
	}
	hit := physicalHit{victim: pos}
	for _, ref := range refs {
		hit.amount += ref.amount
	}
	flags := uint32(1)
	if missile {
		if _, valid := t.barrier(pos, pos); !valid {
			return false
		}
		if v.action == 43 && capable(&v.effects) {
			rate, valid := t.guardRate(actor)
			if !valid {
				return false
			}
			hit.amount = max(1, reducedHit(hit.amount, rate))
		}
	} else {
		flags |= 0x10000
		if hit.amount < 0 {
			hit.amount = 1
		}
		if v.magicProtection() == 0 {
			doll, valid := t.dummyDoll(actor, hit.amount, 2)
			if !valid {
				return false
			}
			if doll {
				t.effectsEntry(pos).Fields[64]++
			}
		}
	}
	if v.typeState == 2 {
		hit.amount = 0
	}
	t.finishHit(&hit, v.HP-hit.amount)
	if after, dead := actor.view(t.data.Enemies); after.HP <= 0 && dead&1 == 0 {
		level := int32(1)
		for _, ref := range refs {
			_, a := t.actorAt(ref.position)
			if a == nil {
				return false
			}
			av, _ := a.view(t.data.Enemies)
			level = max(level, av.Level)
			t.killFame(a, actor, false)
		}
		if !missile {
			return t.reflectionDeath(hit, refs, level)
		}
		if !t.settleDeath(pos, hit, &flags) {
			return false
		}
	}
	return t.writeReflections(pos, pos, refs, flags, missile)
}

func (t battleTargets) writeReflections(source, pos int, refs []magicReflection, flags uint32, missile bool) bool {
	for i, ref := range refs {
		display := flags
		if missile {
			display |= ref.effect
		}
		if !t.writeMagic(source, pos, ref.position, display, ref.amount, i == len(refs)-1, missile) {
			return false
		}
	}
	return true
}
