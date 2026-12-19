package game

type combinationDamage struct {
	total, guardRate int32
	severity         int
}

type combinationHit struct {
	amount, flags  int32
	effect         uint32
	source, victim int
	wear           bool
}

func (t battleTargets) combinationHit(attacker, target int, damage int32, members int, rate float32, last bool, state *combinationDamage) (combinationHit, bool) {
	out := combinationHit{source: attacker, victim: target, amount: max(1, damage)}
	_, a := t.actorAt(attacker)
	_, d := t.actorAt(target)
	if state == nil || state.severity < 0 || state.severity > 2 || members < 1 || members > 10 || a == nil || d == nil {
		return out, false
	}
	av, _ := a.view(t.data.Enemies)
	dv, _ := t.damageView(target, t.data.Enemies)
	effect := dv.physics()
	out.effect = effect
	out.wear = effect != 0x4000 && effect != 0x8000 && effect != 0x10000000
	if effect == 0x2000 {
		out.source, out.victim = target, attacker
	}
	if !out.wear || effect == 0x2000 && !av.Ranged(a.Commands[0].Action, a.Commands[0].Tech) {
		if effect == 0x10000000 {
			out.amount = 0
		}
		hit, ok := t.physicalHit(attacker, target, out.amount, 0, 0)
		if !ok {
			return out, false
		}
		out.flags, out.amount = hit.flags, hit.amount
	} else {
		if dv.action == 43 && capable(&dv.effects) {
			value, ok := t.guardRate(d)
			if !ok {
				return out, false
			}
			state.guardRate = value
			out.effect, out.source, out.victim = 0x400, attacker, target
		}
		reduced := max(1, reducedHit(out.amount, state.guardRate))
		factor := float32(float32(members)*rate) + 1
		out.amount = speedInt(factor * float32(reduced))
		state.total += out.amount
	}
	if last {
		hit, ok := t.physicalHit(attacker, target, max(1, state.total), -1, 2)
		if !ok {
			return out, false
		}
		state.total, state.severity, out.flags = hit.amount, hit.severity, hit.flags
		if hit.flags&0x10000000 != 0 {
			state.total = 0
		}
	}
	return out, true
}
