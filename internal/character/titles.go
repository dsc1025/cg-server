package character

import "github.com/dsc1025/cg-server/internal/resource"

func titleCompare(v, n int32, op int) bool {
	switch op {
	case 0:
		return v <= n
	case 1:
		return v >= n
	case 2:
		return v != n
	case 3:
		return v > n
	case 4:
		return v < n
	case 5:
		return v == n
	}
	return false
}

func (l *Login) titleCondition(c resource.Condition) bool {
	a, s := &l.State, &l.Status
	switch c.Kind {
	case 0, 1:
		items := l.Items
		if c.Kind == 1 {
			items = items[:min(8, len(items))]
		}
		if c.Operator == 2 {
			for _, item := range items {
				if item != nil && item.Fields[0] == c.Args[0] {
					return false
				}
			}
			return true
		}
		for _, n := range c.Args {
			if n == -1 {
				break
			}
			for _, item := range items {
				if item != nil && item.Fields[63] != 0 && titleCompare(item.Fields[0], n, c.Operator) {
					return true
				}
			}
		}
		return false
	case 2:
		return true
	case 5, 50:
		return false
	case 49:
		event := c.Args[0]
		index := event
		if event < 0 {
			index += 31
		}
		return event != -1 && uint32(index) < 1024 && uint32(a.EndEvents[index/32])&(1<<(event&31)) != 0
	}
	values := [...]int32{
		0, 0, 0, a.Fame, s.Modifiers[1], 0, a.Vital, a.Str, a.Tough, a.Quick, a.Magic,
		a.Power, a.Dex, a.Intelligence, a.MainJob, a.Luck, a.Critical, a.Counter, a.HitRate, a.Avoid,
		a.DeadCount, a.DamageCount, a.KillPetCount, a.Gold, a.LoginCount, a.TalkCount, a.GetPetCount,
		a.SendMailCount, a.MergeItemCount, a.WalkCount, a.DeadPetCount, a.ResurrectPetCount,
		a.HealPetCount, a.CaptureCount, a.DuelPoint, s.Values[0], s.Values[1], s.Values[2],
		s.Values[3], s.Values[4], s.Values[5], s.Values[6], s.Values[0], s.Values[0], a.BaseBaseImageNumber,
		s.Modifiers[3], s.Modifiers[4], s.Modifiers[5], s.Modifiers[6],
	}
	for _, n := range c.Args {
		if n == -1 {
			break
		}
		if titleCompare(values[c.Kind], n, c.Operator) {
			return true
		}
	}
	return false
}

func (l *Login) SetTitleSlot(slot int, title Title) {
	l.Titles[slot] = title
	l.State.Titles[slot], l.State.TitleMakerIDs[slot] = title.ID, title.Maker
}

func (l *Login) AddTitle(names map[int32]string, id int32) bool {
	if _, ok := names[id]; !ok || id < 0 {
		return false
	}
	empty, highest := -1, int32(-1)
	for i, t := range l.Titles {
		if t.ID == id {
			return false
		}
		if t.ID == -1 {
			if empty == -1 {
				empty = i
			}
		} else if _, ok := names[t.ID]; ok && t.ID >= 0 {
			highest = max(highest, t.Maker)
		} else {
			l.SetTitleSlot(i, Title{ID: -1, Maker: -1})
		}
	}
	if empty < 0 {
		return false
	}
	l.SetTitleSlot(empty, Title{ID: id, Maker: highest + 1, Text: names[id]})
	return true
}

func (l *Login) RemoveTitle(id int32) bool {
	lost := false
	for i, t := range l.Titles {
		if t.ID == id && id >= 0 {
			l.SetTitleSlot(i, Title{ID: -1, Maker: -1})
			if l.State.IndexOfEqTitle == int32(i) {
				l.State.IndexOfEqTitle = -1
			}
			lost = true
		}
	}
	return lost
}

func (l *Login) UpdateTitles(g *resource.Growth, event int) (added, removed int, ok bool) {
	if event < 0 || event > 2 {
		return 0, 0, false
	}
	var ids []int32
	matches := make(map[int32]bool)
	for _, rule := range g.Rules {
		if event == 1 && !rule.Equipment || event == 2 && !rule.Fame {
			continue
		}
		match := true
		for _, c := range rule.Conditions {
			if len(c.Args) == 0 || c.Args[0] == -1 {
				break
			}
			if c.Kind < 0 || c.Kind > 50 {
				return 0, 0, false
			}
			if !l.titleCondition(c) {
				match = false
				break
			}
		}
		if _, found := matches[rule.ID]; !found {
			ids = append(ids, rule.ID)
		}
		matches[rule.ID] = matches[rule.ID] || match
	}
	for _, id := range ids {
		if id == -1 {
			break
		}
		if _, found := g.Titles[id]; !found || id < 0 {
			continue
		}
		if matches[id] {
			if l.AddTitle(g.Titles, id) && id != 0 {
				added++
			}
			continue
		}
		if l.RemoveTitle(id) {
			removed++
		}
	}
	return added, removed, true
}
