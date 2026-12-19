package game

import "strings"

func (s *strikeContext) fpAmount(pos, target int) (int32, bool) {
	_, a := s.actorAt(pos)
	_, d := s.actorAt(target)
	tech := inputTech(s.data.Skills, a.Commands[0].Tech)
	if tech == nil || !strings.Contains(tech.Text[2], "FR:") {
		return 0, false
	}
	rate, ok := s.strikeOption(a, "FR:", 0)
	if !ok {
		return 0, false
	}
	src, _ := s.damageView(pos, s.data.Enemies)
	dst, _ := s.damageView(target, s.data.Enemies)
	source, ok := s.treatment(src, s.data.Progression.Battle, 14)
	if !ok {
		return 0, false
	}
	defense, ok := s.treatment(dst, s.data.Progression.Battle, 16)
	if !ok {
		return 0, false
	}
	amount := damageInt(float64(float32(dst.FP)) * (float64(float32(rate)) * 0.01))
	divisor := int32(10000)
	if d.equipmentFlags()&0x10 != 0 {
		divisor = 20000
	}
	amount = (amount*source*defense + 5000) / divisor
	return speedInt(float32(amount) * s.secondary), true
}

func (s *strikeContext) fpEffect(pos int, result strikeResult, amount int32) (physicalHit, bool) {
	target := result.target
	hit := physicalHit{victim: target, amount: amount}
	if result.outcome == 3 {
		return hit, true
	}
	if blocked, ok := s.barrier(pos, target); !ok || blocked {
		hit.flags = 0x20000000
		return hit, ok
	}
	dst, _ := s.damageView(target, s.data.Enemies)
	e := s.effectsEntry(target)
	hit.flags = int32(dst.physics())
	switch hit.flags {
	case 0x2000:
		_, a := s.actorAt(pos)
		v, _ := a.view(s.data.Enemies)
		if v.Ranged(a.Commands[0].Action, a.Commands[0].Tech) {
			hit.flags = 0
		} else {
			hit.victim = pos
			if uint(pos) < 20 {
				s.HitCounts[pos]++
			}
			e.consumeProtection()
		}
	case 0x4000:
		e.consumeProtection()
	case 0x8000:
		if e.Fields[7] < 2 {
			e.consumeProtection()
		} else {
			e.Fields[7]--
		}
	case 0x10000000:
		hit.amount = 0
	}
	_, victim := s.actorAt(hit.victim)
	v, _ := victim.view(s.data.Enemies)
	s.healFP(hit.victim, max(0, v.FP-hit.amount)-v.FP)
	return hit, true
}

func (s *strikeContext) resourceFlags(pos int, result strikeResult, hit physicalHit, piercing bool) uint32 {
	flags := s.physicalFlags(pos, result, hit, false)
	e, a := s.actorAt(hit.victim)
	if !piercing {
		e = s.effectsEntry(hit.victim)
	}
	if a.Commands[0].Action == 1 && e.Fields[66] < 1 && e.Fields[67] < 1 {
		return flags | 4
	}
	if e.Fields[66] > 0 && (!piercing || hit.amount > 0) && (result.outcome == 3 || hit.flags == 0) {
		e.Fields[66] = 0
		flags |= 0x100000
	}
	return flags
}

func (s *strikeContext) fpHit(pos, target, format int) (int, bool) {
	result, ok := s.resourceStrike(pos, target)
	if !ok {
		return 0, false
	}
	amount, ok := s.fpAmount(pos, result.target)
	if !ok {
		return 0, false
	}
	hit, ok := s.fpEffect(pos, result, amount)
	if !ok {
		return 0, false
	}
	flags := s.resourceFlags(pos, result, hit, false)
	if !s.criticalInjury(pos, result, hit, false, &flags) {
		return 0, false
	}
	repeats := 0
	if result.outcome != 3 {
		source := pos
		if hit.flags == 0x2000 {
			source = result.target
		}
		_, victim := s.actorAt(hit.victim)
		if hit.amount > 0 && (result.cover < 0 || victim.Commands[0].Action != 2502) {
			wear, valid := s.restoreDurability(source, hit.victim)
			if !valid {
				return 0, false
			}
			flags |= wear
		}
		if hit.flags == 0 || hit.flags == 0x2000 {
			repeats = 1
		}
	}
	return s.resourceOutput(pos, target, format, result.cover, flags, hit.amount, repeats)
}
