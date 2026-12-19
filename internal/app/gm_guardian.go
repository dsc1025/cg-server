package app

import (
	"fmt"
	"strconv"
	"strings"
)

func (c *gmCall) checkFavor() string {
	if c.args != "" {
		return c.invalid()
	}
	d := c.s.cfg.data
	if d == nil || d.Items == nil {
		return textPacket("Zd", "Guild monster favorite data unavailable.")
	}
	name := func(id int32) string {
		if i, ok := d.Items.Index[id]; ok && i >= 0 && i < len(d.Items.Templates) {
			return d.Items.Templates[i].Text[0]
		}
		return c.s.cfg.messages[1853]
	}
	var b strings.Builder
	for _, f := range d.Guild.Favorites {
		reward := name(f[3])
		if f[3] == -1 {
			reward = c.s.cfg.messages[1854]
		}
		b.WriteString(textPacket("Zd", fmt.Sprintf("(%d) %s(+%d) -> %d%%(%d) %s", f[0], name(f[0]), f[1], f[2], f[3], reward)))
	}
	return b.String()
}
func (c *gmCall) guardian() string {
	id := c.v.login.State.GuildID
	g := c.s.guilds[id]
	if strings.HasPrefix(c.name, "check") {
		if c.args != "" {
			return c.invalid()
		}
		if g == nil || g.RoomType < 0 || g.RoomType >= 3 {
			return ""
		}
		r := g.Guardians[g.RoomType]
		switch c.name {
		case "checkisuse":
			return gmChat(fmt.Sprintf("isUse = %d", r.UseValue()), 4)
		case "checkmonsname":
			return gmChat("monsterName = "+r.Name, 4)
		default:
			return gmChat(fmt.Sprintf("roomID = %d", g.RoomType+1), 4)
		}
	}
	args := strings.Fields(c.args)
	if len(args) != 2 {
		return c.invalid()
	}
	i, ok := gmNumber(args[0])
	if !ok || i >= 3 {
		return c.invalid()
	}
	c.target = fmt.Sprintf("guild=%d guardian=%d", id, i)
	if g == nil {
		return c.fail("guild not found")
	}
	r := &g.Guardians[i]
	if c.name == "setmonsname" {
		if len(args[1]) >= 25 {
			return c.invalid()
		}
		r.Name = args[1]
	} else {
		n, err := strconv.ParseInt(args[1], 10, 32)
		if err != nil {
			return c.invalid()
		}
		r.Use = int32(n)
		r.Active = n != 0
	}
	c.s.syncGuildGuardians(g)
	return textPacket("Zd", "GM command completed.")
}
