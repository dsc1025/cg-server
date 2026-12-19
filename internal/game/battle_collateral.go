package game

import "fmt"

func (s *strikeContext) selfHit(pos, first int) bool {
	if !battlePosition(pos) {
		return false
	}
	if _, a := s.actorAt(pos); a == nil {
		return true
	}
	if pos < 20 {
		s.HitCounts[pos]++
	}
	cover, ok := s.cover(pos, pos, -1)
	if !ok {
		return false
	}
	target := pos
	var flags uint32
	if cover >= 0 && cover != first {
		target = cover
		flags = 0x200
		if cover < 20 {
			s.HitCounts[cover]++
		}
	}
	if !s.collateralHit(pos, target, pos, &flags) {
		return false
	}
	return target == pos || target >= 20 || s.Output.Append(fmt.Sprintf("%X|", target))
}

func (s *strikeContext) collateralHits(pos int) bool {
	if !battlePosition(pos) {
		return false
	}
	side := pos / 10
	if pos >= 50 {
		side = pos - 50
	} else {
		s.HitCounts[pos]++
	}
	var flags uint32
	for i := 0; i < 5; i++ {
		target := s.collateral(pos, side, i)
		if target == -2 {
			return false
		}
		if target < 0 {
			continue
		}
		if !s.collateralHit(pos, target, target, &flags) {
			return false
		}
	}
	return true
}

func (s *strikeContext) collateralHit(pos, target, display int, flags *uint32) bool {
	result, ok := s.strike(pos, target, 0, -1, true)
	if !ok {
		return false
	}
	hit, ok := s.physicalHit(pos, target, result.damage, 0, 0)
	if !ok {
		return false
	}
	// Collateral display flags accumulate across the row. Settlement follows the original defender.
	*flags |= s.physicalFlags(pos, result, hit, false)
	hit.victim = target
	if !s.settleStrike(pos, result, hit, false, flags) {
		return false
	}
	return s.writePhysical(pos, display, 3, *flags, hit.amount)
}
