package game

import (
	"fmt"
	"strings"
)

type physicalPlan struct {
	targets        []int
	format, groups int
}

func (s *strikeContext) skillPlan(pos, target, count int, a *BattleActor) (physicalPlan, bool) {
	cmd := a.Commands[0]
	tech := inputTech(s.data.Skills, cmd.Tech)
	level := int32(-1)
	text := ""
	if tech != nil {
		level, text = tech.Fields[3], tech.Text[2]
	}
	plan := physicalPlan{format: 5, groups: 1, targets: []int{target}}
	var ok bool
	weapon := int(s.WeaponClass)
	switch cmd.Action {
	case 28, 33, 38:
		plan.format, plan.groups = 6, min(count, 40)
		plan.targets, ok = s.selectTargets(pos, target, true)
		return plan, ok && count >= 0
	case 16:
		if cmd.Tech == -1 || a.Player != nil && min(a.Player.State.Level, a.Player.Status.LevelLimit) < (level*5-5)*2 {
			return physicalPlan{}, true
		}
		mode := -1
		if _, raw, found := strings.Cut(text, "MD:"); found {
			fmt.Sscanf(raw, "%d", &mode)
		}
		if mode < 0 {
			mode = int(level % 2)
		}
		plan.targets, ok = s.repeat(target, count, mode != 0)
		if !ok {
			return plan, false
		}
		if mode != 0 {
			plan.targets, ok = s.spreadHits(target, plan.targets)
			if !ok {
				return plan, false
			}
		}
		if weapon == 4 {
			plan.format = 6
		}
	case 24:
		plan.targets, ok = s.repeat(target, count, true)
		if !ok {
			return plan, false
		}
	case 18, 4000:
		limit, ok := s.strikeOption(a, "AN:", 1)
		if !ok {
			return plan, false
		}
		if strings.Contains(text, "AM:") {
			upper, valid := s.strikeOption(a, "AM:", limit)
			if !valid {
				return plan, false
			}
			limit, ok = s.draw(limit, upper)
			if !ok {
				return plan, false
			}
		}
		plan.targets, ok = s.sweep(pos, target, int(limit), cmd.Action == 4000)
		if !ok || len(plan.targets) == 0 || cmd.Tech == -1 {
			return physicalPlan{}, ok
		}
		rate, ok := s.strikeOption(a, "DD:", 0)
		if !ok {
			return plan, false
		}
		capRate := int32(125)
		if cmd.Action == 4000 {
			capRate = 90
		}
		if level > 1 {
			totals := [...]int32{100, 200, 300, 300, 400, 400, 500, 500, 600, 700}
			n := int32(len(plan.targets))
			capRate = (totals[min(9, level-1)]-n*100)/4/n + 100
		}
		if _, raw, found := strings.Cut(text, "DMX:"); found {
			fmt.Sscanf(raw, "%d", &capRate)
		}
		s.factor = float32(float64(float32(min(rate, capRate))) * 0.01)
		plan.format = 6
		return plan, true
	case 17, 32, 2500, 2501, 2503, 2506, 4001, 4002:
		if cmd.Tech < 0 {
			return physicalPlan{}, true
		}
	}
	if cmd.Action != 4003 {
		rate := int32(-1)
		if cmd.Tech >= 0 {
			rate, ok = s.strikeOption(a, "DD:", 0)
			if !ok {
				return plan, false
			}
		}
		s.factor = float32(float64(float32(rate+100)) * 0.01)
	}
	if cmd.Action == 16 {
		return plan, true
	}
	if cmd.Action == 24 {
		plan.targets, ok = s.spreadHits(target, plan.targets)
		if !ok {
			return plan, false
		}
	}
	if weapon == 5 || weapon == 6 {
		lo, hi, scale := int32(1), int32(6), 0.1
		if weapon == 5 {
			lo, hi = 5, 8
		} else if cmd.Action == 4002 || cmd.Action == 2506 {
			lo = 1000
			if cmd.Action == 2506 {
				lo = 4000
			}
			lo, ok = s.strikeOption(a, "MIN:", lo)
			if !ok {
				return plan, false
			}
			hi, ok = s.strikeOption(a, "MAX:", 6000)
			if !ok {
				return plan, false
			}
			scale = 0.0001
		}
		draw, valid := s.draw(lo, hi)
		if !valid {
			return plan, false
		}
		s.factor = float32(float64(float32(draw)) * scale * float64(s.factor))
	}
	attacks := 1
	if weapon == 4 {
		attacks, ok = s.weaponAttacks(a)
		if !ok {
			return plan, false
		}
	}
	hits, status := s.weather(pos, target, weapon, attacks)
	if status == -2 {
		return plan, false
	}
	if status == 1 {
		plan.format = 6
		if weapon == 4 && len(plan.targets) > len(hits) {
			copy(plan.targets, hits)
		} else {
			plan.targets = hits
		}
	}
	return plan, true
}

func (t battleTargets) physicalSkill(pos int, r BattleRules) bool {
	e, a := t.actorAt(pos)
	cmd := &a.Commands[0]
	if cmd.Action == 24 && t.WeaponClass != 4 {
		if a.Player != nil {
			cmd.Action, cmd.Tech = 4, -1
			return t.normalAttack(pos, r)
		}
		t.WeaponClass = 4
	}
	count, ok := t.modifiers(a, t.data)
	if !ok {
		return false
	}
	if cmd.Action == 2503 {
		wait, valid := t.strikeOption(a, "WT:", 1)
		if !valid {
			return false
		}
		e.Fields[48] = wait
		if a.Commands[1].Action != -1 {
			a.Commands[1].Action = 2504
		}
	}
	target := int(cmd.Target)
	grouped := cmd.Action == 28 || cmd.Action == 33 || cmd.Action == 38
	if !grouped && cmd.Action != 18 && cmd.Action != 4000 && !t.Reachable(pos, target, t.data.Enemies) {
		target, ok = t.retarget(pos, target)
		if !ok {
			return false
		}
	}
	s := strikeContext{battleTargets: t, rules: r, factor: 1, secondary: e.secondaryFactor()}
	plan, ok := s.skillPlan(pos, target, int(count), a)
	if !ok || plan.groups == 0 {
		return ok
	}
	if cmd.Action == 2501 {
		plan.format = 6
	}
	charged, ok := t.chargeSkill(pos)
	if !ok || !charged || len(plan.targets) == 0 {
		return ok
	}
	cost, ok := t.skillCost(a)
	if !ok {
		return false
	}
	header := fmt.Sprintf("SKL|s%X|f%X|i49|l1E|pFFFFFFFF|w%X|", uint32(cmd.Tech), uint32(cost), uint32(t.Animation))
	if plan.format == 6 {
		header += fmt.Sprintf("a%X|", pos)
	}
	last, code, skip := -1, 0, false
	first := -1
	for group := 0; group < plan.groups && t.present(pos, false); group++ {
		if !t.available(plan.targets[0]) {
			alt, valid := t.retarget(pos, plan.targets[0])
			if !valid {
				return false
			}
			if alt < 0 {
				if group == 0 {
					return true
				}
				break
			}
		}
		if !t.Output.Append(header) {
			return false
		}
		for i, n := range plan.targets {
			if n < 0 || !t.present(pos, false) {
				break
			}
			_, def := t.actorAt(n)
			if n == pos || !t.available(n) || def.State == 5 {
				if cmd.Action == 18 || cmd.Action == 4000 {
					continue
				}
				n, ok = t.retarget(pos, target)
				if !ok {
					return false
				}
				if n < 0 || n == pos {
					last = -1
					code = 0
					continue
				}
			}
			*t.Target(i) = int32(n)
			plan.targets[i] = n
			if group == 0 && i == 0 {
				t.checkTargetFame(a, n, false)
			}
			last = n
			switch cmd.Action {
			case 23:
				code, ok = s.fpHit(pos, n, plan.format)
			case 76:
				code, ok = s.goldHit(pos, n, plan.format)
			case 77:
				code, ok = s.experienceHit(pos, n, plan.format)
			case 80:
				code, ok = s.drainHit(pos, n, plan.format)
			case 2501:
				code, ok = s.pierceHit(pos, n)
			default:
				code, ok = s.attackOnce(pos, n, plan.format, false)
			}
			if !ok {
				return false
			}
			if cmd.Action == 33 {
				if code == 2 {
					continue
				}
				rate, valid := s.strikeOption(a, "DD:", 0)
				if !valid {
					return false
				}
				if cmd.Tech < 0 {
					rate = -1
				}
				s.factor = float32(float64(100+rate) * 0.01)
			}
			if code == 2 || code == 3 {
				skip = true
			}
			if first < 0 && code != 3 {
				first = n
			}
		}
	}
	*t.Target(len(plan.targets)) = -1
	if code == 2 && t.coverPosition != -1 {
		last, skip = t.coverPosition, false
	}
	if !grouped && !skip && uint32(t.WeaponClass)-4 >= 3 && cmd.Action != 18 && cmd.Action != 24 && cmd.Action != 27 && cmd.Action != 4000 {
		pos, ok = s.counters(last, pos)
		if !ok {
			return false
		}
	}
	if cmd.Action == 2506 && !s.selfHit(pos, first) {
		return false
	}
	if cmd.Action == 4002 && !s.collateralHits(pos) {
		return false
	}
	return t.Output.Append("FF|")
}
