package resource

type Rule struct{ Condition, Target, Action, Parameter int32 }
type AI [10]Rule
type Command struct{ Action, Target, Tech int32 }

var skillAction = map[int32]int32{0: 16, 1: 17, 3: 17, 4: 18, 5: 22, 6: 23, 7: 40, 8: 43, 9: 41, 10: 44, 11: 42, 12: 60, 19: 46, 20: 46, 21: 46, 22: 46, 23: 46, 24: 46, 25: 46, 26: 46, 27: 46, 28: 46, 29: 46, 30: 46, 31: 47, 32: 48, 33: 48, 34: 48, 35: 48, 36: 48, 37: 48, 38: 48, 39: 48, 40: 48, 41: 48, 42: 48, 43: 48, 44: 48, 45: 48, 46: 48, 47: 48, 48: 48, 49: 48, 50: 58, 51: 58, 52: 58, 53: 58, 88: 58, 54: 59, 55: 51, 56: 55, 57: 52, 58: 54, 59: 53, 60: 56, 61: 45, 62: 45, 63: 45, 64: 57, 65: 57, 66: 57, 67: 49, 72: 64, 75: 74, 76: 74, 77: 74, 78: 74, 79: 74, 80: 74, 81: 80, 82: 78, 83: 79, 84: 77, 85: 75, 86: 73, 87: 76, 93: 81, 94: 25, 95: 24, 96: 26, 97: 82, 257: 2601, 258: 2600, 259: 2602, 1001: 2500, 1002: 2500, 1003: 74, 1004: 2501, 1005: 2502, 1006: 2503, 2005: 4000, 4001: 4001, 4002: 4002, 4003: 4003}
var specialAction = map[int32]int32{7300: 4, 7400: 1, 15000: 2, 16000: 2, 15001: 6, 15002: 0}

func parseAI(raw string) map[int32]AI {
	out := make(map[int32]AI)
	var f [41]int32
	fill(f[:], -1)
	rows(raw, 256, func(row []string) {
		columns(row, f[:])
		if len(row) < 41 {
			return
		}
		if _, exists := out[f[0]]; !exists {
			var a AI
			for i := range a {
				a[i] = Rule{f[1+i], f[11+i], f[21+i], f[31+i]}
			}
			out[f[0]] = a
		}
		fill(f[:], -1)
	})
	return out
}
func (a AI) Choose(s AISelf, b *Battle, actor int32, previous int, c *Skills, r Random, cmd *Command) int {
	if b == nil || b.Side < 0 || b.Side > 1 || c == nil || r == nil || cmd == nil {
		return -2
	}
	for i, v := range a {
		if previous == i+1 || v.Condition < 0 || v.Condition > 94 {
			continue
		}
		pass := b.Condition(int(v.Condition), s, r)
		if pass > 0 {
			pass = roll(r, v.Parameter)
		}
		if pass < 0 {
			return -2
		}
		if pass == 0 {
			continue
		}
		if v.Target >= 0 && v.Target <= 43 {
			p := b.Target(int(v.Target), actor, r)
			if p == -1 {
				continue
			}
			cmd.Target = p
		}
		cmd.Tech = -1
		if act, ok := specialAction[v.Action]; ok {
			cmd.Action = act
			return i
		}
		id := int32(-1)
		if n, ok := c.TechIndex[v.Action]; ok {
			id = c.Techs[n].Fields[2]
		}
		if b.Flags&16 != 0 && b.Blocks > 0 {
			if n, ok := c.SkillIndex[id]; ok && c.Skills[n].Fields[2] == 3 {
				continue
			}
		}
		if act, ok := skillAction[id]; ok {
			cmd.Action = act
		}
		cmd.Tech = v.Action
		return i
	}
	return -1
}

func (cmd Command) BattleTarget(c *Skills) int32 {
	n, ok := c.TechIndex[cmd.Tech]
	if !ok {
		return cmd.Target
	}
	f := c.Techs[n].Fields[5]
	if f&64 == 0 {
		if f&128 != 0 {
			return cmd.Target + 20
		}
		if f&256 != 0 {
			if cmd.Target > 9 {
				return 41
			}
			return 40
		}
	}
	return cmd.Target
}

func (c *Skills) ActionForTech(tech int32) (int32, bool) {
	if v, ok := specialAction[tech]; ok {
		return v, true
	}
	idx, ok := c.TechIndex[tech]
	if !ok {
		return 0, false
	}
	v, ok := skillAction[c.Techs[idx].Fields[2]]
	return v, ok
}
