package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/storage"
	"strconv"
	"strings"
)

func (c *gmCall) guildInfo() string {
	s := c.s
	args := strings.Fields(c.args)
	id := c.v.login.State.GuildID
	var change storage.GuildChange
	label := "title set"
	invalid := "invalid guild title arguments"
	if c.name == "changeGuildName" {
		if len(args) != 2 || len(args[0]) >= 32 || len(args[1]) >= 32 {
			return c.fail("usage: [changeGuildName guild-name room-name]")
		}
		change.Title, change.Name, change.Room = -1, args[0], args[1]
		label = args[0] + " / " + args[1]
		c.target = fmt.Sprintf("guild=%d", id)
	} else {
		var ok bool
		if len(args) > 0 {
			if id, ok = gmNumber(args[0]); !ok {
				return c.fail(invalid)
			}
		}
		if c.name == "addGuildTitle" {
			if len(args) != 4 || len(args[1]) >= 32 {
				return c.fail(invalid)
			}
			bits, err := strconv.ParseInt(args[2], 10, 32)
			if err != nil {
				return c.fail(invalid)
			}
			// Match the permission byte restored from MySQL's signed TINYINT.
			change.Name, change.Permissions = args[1], int32(uint8(bits))
			change.Title, ok = gmNumber(args[3])
		} else {
			if len(args) > 2 {
				return c.fail(invalid)
			}
			label = "title cleared"
			if len(args) < 2 || args[1] == "-1" {
				change.ClearTitles, change.Title, ok = true, -1, true
				label = "all titles cleared"
			} else {
				change.Title, ok = gmNumber(args[1])
			}
		}
		if !ok || change.Title >= 32 {
			return c.fail(invalid)
		}
		c.target = fmt.Sprintf("guild=%d title=%d permissions=%d", id, change.Title, change.Permissions)
	}
	g := s.guilds[id]
	if g == nil {
		return c.fail("guild not found")
	}
	if s.guildUpdates[id] != nil {
		return c.fail("guild update pending")
	}
	unchanged := false
	switch {
	case change.ClearTitles:
		unchanged = g.Titles == [32]string{} && g.Permissions == [32]int32{}
	case change.Title < 0:
		unchanged = g.Name == change.Name && g.Room == change.Room
	default:
		unchanged = g.Titles[change.Title] == change.Name && g.Permissions[change.Title] == change.Permissions
	}
	reply := func(status string) string {
		return textPacket("Zd", fmt.Sprintf("Guild %d: %s. %s", id, label, status))
	}
	apply := func() string {
		if s.applyGuildInfo(g, change, c.q.now) {
			return "ok"
		}
		if c.name == "changeGuildName" {
			return "guild name update failed"
		}
		return "title changed with notification failure"
	}
	if unchanged {
		c.result = apply()
		return reply(c.result)
	}
	report := func(status string) {
		s.cfg.events.print("[GM] account=%q registration=%d command=%s target=%q result=%q", c.v.lock.Key.Account, c.v.lock.Key.Registration, c.name, c.target, status)
		if s.observer(c.p) == c.v {
			s.sendSelection(c.p, []byte(reply(status)))
		}
	}
	if !s.submitGuildChange(g, change, func() { report(apply()) }, func() { report("guild update failed") }) {
		return c.fail("guild update unavailable")
	}
	c.result = "queued"
	return ""
}

func (c *gmCall) guildList() string {
	id := c.v.login.State.GuildID
	if c.args != "" {
		var ok bool
		if id, ok = gmNumber(c.args); !ok {
			return c.fail("invalid guild ID")
		}
	}
	members := c.name == "getGuildMemberList"
	label := "titles"
	if members {
		label = "members"
	}
	g := c.s.guilds[id]
	var out strings.Builder
	shown := 0
	switch {
	case id < 0:
		c.result = "not in a guild"
	case g == nil:
		c.result = "guild not found"
	case members:
		format := c.s.cfg.messages[2218]
		if format == "" {
			format = "名稱 : %s 等級 : %d 稱號ID : %d 索引編號 : %d"
		}
		for _, m := range g.Members {
			out.WriteString(gmChat(fmt.Sprintf(format, m.Name, m.Level, m.Title, m.Sequence), 0))
			shown++
		}
	default:
		format := c.s.cfg.messages[2217]
		if format == "" {
			format = "稱號%d : %s : %d"
		}
		for i, name := range g.Titles {
			if name == "" {
				continue
			}
			out.WriteString(gmChat(fmt.Sprintf(format, i, name, g.Permissions[i]), 4))
			shown++
		}
	}
	c.target = fmt.Sprintf("guild=%d %s=%d", id, label, shown)
	out.WriteString(textPacket("Zd", fmt.Sprintf("Guild %d: %d %s. %s", id, shown, label, c.result)))
	return out.String()
}
