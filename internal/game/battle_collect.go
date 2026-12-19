package game

import "github.com/dsc1025/cg-server/internal/resource"

func (b *BattleRuntime) CollectOrder(d *resource.Data, rules BattleRules, override *int8) bool {
	if d == nil || d.Skills == nil || !b.initialized {
		return false
	}
	draw, ok := b.draw(0, 99)
	if !ok {
		return false
	}
	chance, fast := rules.NormalChance, 2
	if b.Type == 2 {
		chance, fast = rules.DuelChance, 4
	}
	if override != nil {
		chance = int(*override)
	}
	mode := 0
	if int(draw) < chance {
		mode = fast
	}
	order := make([]BattleAction, 0, 42)
	players := make([]int, 0, 10)
	for side := range b.Roster {
		for slot := 0; slot < 10; slot++ {
			e := &b.Roster[side][slot]
			e.Fields[3] &^= 1
			a := &e.Actor
			if a.Number < 0 {
				continue
			}
			a.LastTarget = -1
			if a.PendingStatus >= 1 && a.PendingStatus <= 6 {
				n, ok := b.draw(0, 100)
				if !ok {
					return false
				}
				if n < a.PendingRate {
					e.Fields[64+a.PendingStatus] = 1
					a.PendingStatus = 0
				}
			}
			speedEntry := e
			if a.Player != nil {
				players = append(players, a.Number)
				if a.Mount != nil {
					a = a.Mount
					if a.Pet == nil {
						continue
					}
					speedEntry = &b.Roster[side][slot%5+5]
				}
			}
			if a.Pet != nil {
				owner := b.Entry(a.Owner)
				if owner == nil || owner.Actor.Player == nil || owner.Actor.Player.State.DataFlags1&1 != 0 {
					continue
				}
			}
			first := len(order)
			for j := 0; j < 2; j++ {
				if j == 1 && a.Commands[1].Action == -1 {
					break
				}
				speed, ok := b.actionSpeed(a, speedEntry, j, mode+j, d, rules)
				if !ok {
					return false
				}
				if b.SideFlags[side]&1 != 0 {
					a.ActionFlags |= 0x80
					speed = -1000
				}
				if j == 0 && a.Commands[0].Action == 3000 && a.Commands[0].Target == 1 && a.TypeState == 0 {
					speed = 100000
				}
				if j == 1 && order[first].Speed < speed {
					n, ok := b.draw(0, 10)
					if !ok {
						return false
					}
					speed = order[first].Speed - 50 - n
				}
				order = append(order, BattleAction{Number: a.Number, Side: side, Position: int(e.Fields[0]), Speed: speed, SideFlags: b.SideFlags[side], Secondary: j == 1})
			}
			if b.Type == 2 && b.Round == 0 && (a.Commands[0].Action == 6 || a.Commands[1].Action == 6) {
				a.Commands[0].Action = 6
				order[first].Speed = 100000
			}
		}
	}
	b.Order, b.Players, b.Mode = order, players, mode
	return true
}
