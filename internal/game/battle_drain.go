package game

import "fmt"

func drainRecovery(damage, hp, rate, limit int32) int32 {
	n := damageInt(float64(float32(damage)*float32(rate)) * 0.01)
	if limit != 1 && limit != -1 {
		n = min(n, limit)
	}
	return min(hp, n)
}

func (s *strikeContext) drainDamage(pos int, result strikeResult) (physicalHit, int32, bool) {
	hit := physicalHit{amount: result.damage, victim: result.target}
	if result.outcome == 3 {
		return hit, 0, true
	}
	_, a := s.actorAt(pos)
	_, d := s.actorAt(result.target)
	if a == d {
		return hit, 0, false
	}
	rate, ok := s.strikeOption(a, "AR:", 1)
	if !ok {
		return hit, 0, false
	}
	limit, ok := s.strikeOption(a, "CH:", 1)
	if !ok || hit.amount < 0 {
		return hit, rate, ok
	}
	if blocked, valid := s.barrier(pos, result.target); !valid || blocked {
		hit.flags = 0x20000000
		return hit, rate, valid
	}
	av, _ := a.view(s.data.Enemies)
	dv, _ := s.damageView(result.target, s.data.Enemies)
	e := s.effectsEntry(result.target)
	effect := dv.physics()
	if effect == 0x2000 && av.Ranged(a.Commands[0].Action, a.Commands[0].Tech) {
		effect = 0
	}
	hit.flags = int32(effect)
	var recovered int32
	proposed := dv.HP
	switch effect {
	case 0x2000, 0x4000:
		scaled := float32(float64(e.Fields[7])*0.01)*float32(hit.amount) + float32(hit.amount)
		hit.amount = speedInt(scaled)
		if effect == 0x2000 {
			hit.victim = pos
			proposed = av.HP - hit.amount
			if uint(pos) < 20 {
				s.HitCounts[pos]++
			}
		} else {
			proposed = speedInt(float32(dv.HP) + scaled)
			recovered = drainRecovery(hit.amount, dv.HP, rate, limit)
		}
		e.consumeProtection()
	case 0x10000000:
		hit.amount = 0
	case 0x8000:
		if e.Fields[7] < 2 {
			e.consumeProtection()
		} else {
			e.Fields[7]--
		}
	default:
		if dv.action == 43 && capable(&e.Fields) {
			reduction, valid := s.guardRate(d)
			if !valid {
				return hit, 0, false
			}
			hit.amount = max(1, reducedHit(hit.amount, reduction))
			hit.flags = 0x400
		}
		recovered = drainRecovery(hit.amount, dv.HP, rate, limit)
		s.healHP(pos, recovered)
		proposed -= hit.amount
	}
	s.finishDamage(&hit, proposed, true)
	return hit, recovered, true
}

func (s *strikeContext) drainHit(pos, target, format int) (int, bool) {
	result, ok := s.resourceStrike(pos, target)
	if !ok {
		return 0, false
	}
	hit, recovered, ok := s.drainDamage(pos, result)
	if !ok {
		return 0, false
	}
	flags := s.resourceFlags(pos, result, hit, false)
	if !s.settleStrike(pos, result, hit, false, &flags) {
		return 0, false
	}
	repeats := 0
	if result.outcome != 3 && hit.flags != 0x4000 && hit.flags != 0x8000 && hit.flags != 0x10000000 && hit.flags != 0x20000000 {
		repeats = 1
		_, d := s.actorAt(result.target)
		if hit.amount > 0 && (hit.flags == 0x2000 || result.cover < 0 || d.Commands[0].Action != 2502) {
			wear, valid := s.restoreDurability(pos, result.target)
			if !valid {
				return 0, false
			}
			flags += wear
		}
	}
	if !s.writePhysical(pos, target, format, flags, hit.amount) || !s.Output.Append(fmt.Sprintf("b%X|", uint32(recovered))) {
		return 0, false
	}
	return s.resourceAftermath(pos, target, result.cover, flags, repeats)
}
