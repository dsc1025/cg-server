package app

import (
	"fmt"
	"strconv"
	"strings"
)

func roomRemaining(seconds int32) string {
	var h, m int32
	if seconds > 3600 {
		h = seconds / 3600
		seconds -= 3600 * h
	}
	if seconds > 60 {
		m = seconds / 60
		seconds -= 60 * m
	}
	return gmChat(fmt.Sprintf("    Rest %d:%02d:%02d", h, m, seconds), 0)
}

func (c *gmCall) room() string {
	a := &c.v.login.State
	now := int32(c.q.now.Unix())
	if c.name == "checkroomlimit" {
		c.target += fmt.Sprintf(" room=%d expires=%d", a.HouseID, a.HouseLimit)
		if c.s.cfg.data.Rooms == nil {
			c.result = "room data unavailable"
		}
		if a.HouseID > 0 && a.HouseLimit > now {
			for _, r := range c.s.cfg.data.Rooms {
				if r[0] == a.HouseID {
					return roomRemaining(a.HouseLimit - now)
				}
			}
		}
		return gmChat("You don't have room.", 0)
	}
	args := strings.Fields(c.args)
	c.result = "roomset err"
	if len(args) < 2 {
		return gmChat(c.result, 0)
	}
	id, e := strconv.ParseInt(args[0], 10, 32)
	sec, err := strconv.ParseInt(args[1], 10, 32)
	if e != nil || err != nil {
		return gmChat(c.result, 0)
	}
	line := c.result
	if c.s.world.SetGMRoom(c.v.presence, &c.v.login, int32(id), now+int32(sec), c.s.cfg.messages) {
		line = fmt.Sprintf("roomset %d OK", id)
		c.result = "ok"
	}
	c.target += fmt.Sprintf(" requested_room=%d room=%d expires=%d", id, a.HouseID, a.HouseLimit)
	return gmChat(line, 0) + roomRemaining(a.HouseLimit-now)
}
