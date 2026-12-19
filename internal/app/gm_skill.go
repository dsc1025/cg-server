package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"strconv"
	"strings"
)

func (c *gmCall) job() string {
	job, ok := gmNumber(c.args)
	d := c.s.cfg.data
	if _, found := d.Skills.JobIndex[job]; !ok || !found {
		return c.fail("invalid job or character state")
	}
	rank, family := int32(-1), int32(-1)
search:
	for _, row := range d.Skills.Ancestry {
		for i, id := range row.Fields[1:8] {
			if id == job {
				rank, family = int32(i), row.Fields[0]
				break search
			}
		}
	}
	return c.edit(func(l *character.Login) (string, bool) {
		a := &l.State
		c.target += fmt.Sprintf(" job=%d->%d rank=%d ancestry=%d", a.MainJob, job, rank, family)
		a.MainJob, a.JobRank, a.JobAncestry = job, rank, family
		out, err := jobPacket(l, d)
		return out + gmChat(fmt.Sprintf("Job = %d Job_Ancestry = %d JobRank=%d", job, family, rank), 0), err == nil
	})
}

func (c *gmCall) fame() string {
	const invalid = "invalid arguments or title data unavailable"
	return c.edit(func(l *character.Login) (string, bool) {
		event, out := 0, ""
		if c.name == "fame" {
			n, err := strconv.ParseInt(c.args, 10, 32)
			if err != nil {
				return c.fail(invalid), false
			}
			c.target += fmt.Sprintf(" fame=%d->%d", l.State.Fame, n)
			l.State.Fame = int32(n)
			if l.Recalculate(c.s.cfg.data, c.s.cfg.primary) != nil {
				return c.fail(invalid), false
			}
			event = 2
			out = maskedNumbers("aPc", 0x400000, l.Status.Modifiers[1]) + textPacket("Zd", fmt.Sprintf("fame = %d", l.State.Fame))
		} else if c.args != "" {
			return c.fail(invalid), false
		}
		titles, ok := c.s.eventTitles(l, event)
		return out + titles, ok
	})
}

func (c *gmCall) skillInfo() string {
	l, defs := &c.v.login, c.s.cfg.data.Skills
	var out strings.Builder
	switch c.name {
	case "skillslot", "setskillslot":
		if c.name == "skillslot" && c.args == "" {
			return gmChat(fmt.Sprintf("SkillSlot = %d", l.State.HaveSkillLimit), 4)
		}
		n, ok := gmNumber(c.args)
		if c.name != "setskillslot" || !ok || n < 10 || n > 15 || int(n) > len(l.Skills) {
			return c.fail("invalid skill slot capacity or character state")
		}
		c.target += fmt.Sprintf(" capacity=%d->%d", l.State.HaveSkillLimit, n)
		l.State.HaveSkillLimit = n
		return maskedNumbers("UU", 0x20000, n) + gmChat(fmt.Sprintf(c.s.cfg.messages[1875], n), 4)
	case "checkskilllv":
		job := l.State.MainJob
		if _, found := defs.JobIndex[job]; !found || c.args != "" {
			return c.fail("invalid arguments or job skills unavailable")
		}
		shown := 0
		for _, skill := range defs.Skills {
			limit := defs.Limit(skill.Fields[0], job)
			if skill.Name != "" && limit > 0 {
				out.WriteString(textPacket("Zd", fmt.Sprintf("%s : %d Lv", shortField(skill.Name, 64), limit)))
				shown++
			}
		}
		out.WriteString(textPacket("Zd", fmt.Sprintf("Job %d skill limits queued: %d. ok", job, shown)))
	default:
		if c.args != "" {
			return c.fail("invalid arguments or skills unavailable")
		}
		out.WriteString(gmChat(fmt.Sprintf("job skill have max = %d", l.State.HaveSkillLimit), 0))
		out.WriteString(gmChat("index:   id : level:  exp ; [skillname]", 0))
		for i, skill := range l.Skills {
			if skill.ID == -1 {
				continue
			}
			name := "?"
			if index, ok := defs.SkillIndex[skill.ID]; ok {
				name = shortField(defs.Skills[index].Name, 64)
			}
			out.WriteString(gmChat(fmt.Sprintf("%4d : %4d : %4d : %4d : [%s]", i, skill.ID, skill.Level, skill.Experience, name), 0))
		}
	}
	return out.String()
}

func (c *gmCall) skill() string {
	d := c.s.cfg.data
	defs := d.Skills
	capacity := max(1, min(30, int(c.s.cfg.primary.Integer("maxtechlevel", 11))))
	first, rest, _ := strings.Cut(c.args, " ")
	n, ok := gmNumber(first)
	slot := int(n)
	valid := ok && slot < len(c.v.login.Skills)
	return c.edit(func(l *character.Login) (string, bool) {
		var out strings.Builder
		refresh := func(i int, tech bool) bool {
			packet, err := skillRange(l, defs, i, i+1)
			if err != nil {
				return false
			}
			out.WriteString(packet)
			if tech {
				packet, err = techSelection(l, d, capacity, c.p.login.kind, c.s.cfg.messages, -1, i)
				out.WriteString(packet)
			}
			return err == nil
		}
		switch c.name {
		case "skillsort":
			if valid && rest == "" {
				if dest, changed := l.OrderSkill(slot, -1); changed {
					c.target += fmt.Sprintf(" slots=%d/%d", slot, dest)
					if !refresh(dest, false) || !refresh(slot, false) {
						return "", false
					}
					return out.String() + gmChat("skillsort OK", 0), true
				}
			}
			c.result = "invalid skill slot or character state"
			return gmChat("skillsort NG", 0), false
		case "delskill":
			end := slot + 1
			if c.args == "all" {
				slot, end = 0, len(l.Skills)
			} else if !valid || rest != "" {
				return c.fail("invalid skill slot or character state"), false
			}
			removed := 0
			for i := slot; i < end; i++ {
				if l.Skills[i].ID != -1 {
					removed++
				}
				if !l.DeleteSkill(i) || !refresh(i, false) {
					return "", false
				}
			}
			c.target += fmt.Sprintf(" first=%d removed=%d", slot, removed)
			return out.String() + textPacket("Zd", fmt.Sprintf("Removed %d skills. ok", removed)), true
		case "setallskilllv":
			if !ok || rest != "" || n < 1 || n > 10 {
				return c.fail("invalid level or character state"), false
			}
			c.target += fmt.Sprintf(" level=%d", n)
			for i := range l.Skills {
				skill := &l.Skills[i]
				if skill.ID == -1 {
					continue
				}
				skill.Level = n
				skill.Techs = skill.DisplayTechs(defs, l.State.MainJob, capacity)
				if !refresh(i, true) {
					return "", false
				}
			}
			return out.String(), true
		}
		amount, parsed := gmNumber(strings.TrimLeft(rest, " "))
		var label string
		if c.name == "setskill" {
			if !valid || !parsed || !l.AssignSkill(slot, amount, defs, capacity) {
				return c.fail("invalid skill slot, ID or character state"), false
			}
			label = shortField(defs.Skills[defs.SkillIndex[amount]].Name, 64)
		} else {
			level := c.name == "setskilllv"
			if valid {
				_, valid = defs.SkillIndex[l.Skills[slot].ID]
			}
			if !valid || !parsed || l.Skills[slot].ID == -1 {
				if level {
					return c.fail("invalid skill slot or level"), false
				}
				return c.fail("invalid skill slot or experience"), false
			}
			skill := &l.Skills[slot]
			if level {
				skill.Level = amount
				skill.Techs = skill.DisplayTechs(defs, l.State.MainJob, capacity)
			} else {
				skill.Experience = amount
			}
			label = strconv.Itoa(int(amount))
		}
		c.target += fmt.Sprintf(" slot=%d value=%d", slot, amount)
		if !refresh(slot, c.name != "setskillexp") {
			return "", false
		}
		return out.String() + gmChat(fmt.Sprintf("[%d] = %s", slot, label), 0), true
	})
}
