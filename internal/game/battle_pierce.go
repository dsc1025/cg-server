package game

func (s *strikeContext) pierceHit(pos, first int) (int, bool) {
	if uint(pos) >= 20 || uint(first) >= 20 {
		return 0, false
	}
	code, target := 0, first
	for segment := 0; segment < 2; segment++ {
		if !s.available(pos) || !s.available(target) || s.AtPosition(target).Actor.State == 5 {
			break
		}
		s.HitCounts[target]++
		result, ok := s.strike(pos, target, 0, -1, false)
		if !ok {
			return 0, false
		}
		if result.cover == first {
			s.coverPosition = -1
			return 2, true
		}
		if uint(result.cover) < 20 {
			s.HitCounts[result.cover]++
		}
		hit := physicalHit{amount: result.damage, victim: result.target}
		if result.outcome != 3 {
			hit, ok = s.physicalHit(pos, result.target, result.damage, int32(-3*segment), 0)
			if !ok {
				return 0, false
			}
			if hit.flags == 0x2000 {
				hit.victim = pos
				_, a := s.actorAt(pos)
				v, _ := a.view(s.data.Enemies)
				if segment == 0 && !v.Ranged(a.Commands[0].Action, a.Commands[0].Tech) {
					s.HitCounts[pos]++
				}
			}
		}
		hit.severity = 0
		flags := s.resourceFlags(pos, result, hit, true)
		if !s.settleStrike(pos, result, hit, false, &flags) {
			return 0, false
		}
		connects := result.outcome != 3 && hit.flags != 0x2000 && hit.flags != 0x4000 && hit.flags != 0x8000 && hit.flags != 0x10000000 && hit.flags != 0x20000000
		repeats := 0
		if hit.amount > 0 && (connects || segment == 0 && hit.flags == 0x2000) {
			repeats = 1
			_, victim := s.actorAt(hit.victim)
			if hit.flags == 0x2000 || result.cover < 0 || victim.Commands[0].Action != 2502 {
				source := pos
				if hit.flags == 0x2000 {
					source = result.target
				}
				wear, valid := s.restoreDurability(source, hit.victim)
				if !valid {
					return 0, false
				}
				flags |= wear
			}
		}
		next := -1
		if segment == 0 && target%10 >= 5 && result.cover < 0 && connects && pos != target-5 && s.available(target-5) {
			_, rear := s.actorAt(target - 5)
			if rear.State != 5 {
				_, a := s.actorAt(pos)
				rate, valid := s.strikeOption(a, "SR:", 0)
				if !valid {
					return 0, false
				}
				s.factor = float32(float64(float32(rate)) / 100)
				flags |= 0x80000
				next = target - 5
			}
		}
		current, valid := s.resourceOutput(pos, target, 3, result.cover, flags, hit.amount, repeats)
		if !valid {
			return 0, false
		}
		if segment == 0 {
			code = current
		}
		if next < 0 {
			break
		}
		target = next
	}
	return code, true
}
