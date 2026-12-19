package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"math"
	"strconv"
	"strings"
	"time"
)

func (c *gmCall) adjustTime() string {
	args := strings.Fields(c.args)
	const invalid = "invalid time adjustment"
	if len(args) == 0 {
		return c.fail(invalid)
	}
	var offset int64
	if c.args != "now" {
		unit := int64(1)
		switch args[0] {
		case "day":
			unit = 86400
		case "hour":
			unit = 3600
		case "min":
			unit = 60
		}
		if unit != 1 {
			args = args[1:]
		}
		if len(args) > 1 {
			return c.fail(invalid)
		}
		var n int64
		if len(args) == 1 {
			var err error
			n, err = strconv.ParseInt(args[0], 10, 32)
			if err != nil {
				return c.fail(invalid)
			}
		}
		if unit != 1 && n == 0 {
			n = 1
		}
		offset = int64(c.s.gameOffset/time.Second) + unit*n
	}
	wall := c.q.now.Add(-c.s.roundOffset)
	seconds := wall.Unix() + offset
	if offset < math.MinInt32 || offset > math.MaxInt32 || seconds < 0 || seconds > math.MaxInt32 {
		return c.fail(invalid)
	}
	c.s.gameOffset = time.Duration(offset) * time.Second
	c.target = fmt.Sprintf("offset=%d", offset)
	return textPacket("Zd", fmt.Sprintf("ADJTIME = %d  %s", offset, wall.Add(c.s.gameOffset).Format("2006-01-02 15:04:05")))
}

func (c *gmCall) activeTime() string {
	c.s.guildTimeActive = !c.s.guildTimeActive
	c.target = fmt.Sprintf("guild_monster_time_active=%t", c.s.guildTimeActive)
	id := int32(1851)
	if c.s.guildTimeActive {
		id++
	}
	return textPacket("Zd", c.s.cfg.messages[id])
}

func (c *gmCall) luckOrFame() string {
	end := 0
	for i, b := range c.args {
		if i == 0 && (b == '+' || b == '-') || b >= '0' && b <= '9' {
			end++
			continue
		}
		break
	}
	value, _ := strconv.ParseInt(c.args[:end], 10, 64)
	return c.edit(func(l *character.Login) (string, bool) {
		a := &l.State
		if c.name == "luck" {
			luck := int32(max(1, min(5, value)))
			c.target += fmt.Sprintf(" luck=%d->%d", a.Luck, luck)
			a.Luck, a.LastTimeSetLuck = luck, int32(c.q.now.Unix())
			if l.Recalculate(c.s.cfg.data, c.s.cfg.primary) != nil {
				return c.fail("character calculation or status unavailable"), false
			}
			return maskedNumbers("aPc", 0x200000, l.Status.Modifiers[2]) + gmChat(fmt.Sprintf("Luck=%d ", luck), 4), true
		}
		limits := character.NewTimers(c.s.cfg.primary)
		amount := int32(min(max(0, value), int64(limits.DailyFame)*int64(limits.FameDays), math.MaxInt32))
		c.target += fmt.Sprintf(" famegetvalue=%d->%d", a.FameGetValue, amount)
		a.FameGetValue = amount
		if l.Recalculate(c.s.cfg.data, c.s.cfg.primary) != nil {
			return c.fail("character calculation unavailable"), false
		}
		return gmChat(fmt.Sprintf("FameGetValue=%d ", a.FameGetValue), 4), true
	})
}

func (c *gmCall) fever() string {
	t, a := &c.v.timers, &c.v.login.State
	now := int32(c.q.now.Unix())
	valid := t.MaxHours >= 0 && t.MaxHours <= math.MaxInt32/3600
	if c.name == "feverhavetime" {
		value, err := strconv.ParseInt(c.args, 10, 32)
		if !valid || c.args != "" && err != nil {
			return c.fail("invalid seconds or fever configuration")
		}
		active := t.Active(a, now, false)
		before := a.FeverHaveTime
		prefix := ""
		if active {
			prefix = "Fever active. "
			if c.args != "" {
				c.result = "already active"
			}
		} else {
			if c.args == "" {
				value = int64(before)
			}
			a.FeverHaveTime = max(0, min(int32(value), t.MaxHours*3600))
		}
		left := a.FeverHaveTime
		c.target += fmt.Sprintf(" seconds=%d->%d active=%t", before, left, active)
		return textPacket("Zd", fmt.Sprintf("%sFever time %d:%02d:%02d.", prefix, left/3600, left/60%60, left%60))
	}
	if !valid || c.args != "" {
		return c.fail("invalid arguments or fever configuration")
	}
	previous := t.Fever
	before := previous != 0 && previous-now > 0
	start := c.name == "feverstart"
	active := false
	if start {
		active = t.Active(a, now, true)
	} else {
		t.Stop(a, now)
	}
	state := "stopped"
	if active {
		state = "active"
	}
	if start && !active {
		c.result = "cannot start"
	} else if before == active {
		c.result = "already " + state
	}
	left := max(0, a.FeverHaveTime)
	c.target += fmt.Sprintf(" active=%t->%t seconds=%d", before, active, left)
	packet := ""
	if previous != t.Fever && !c.v.walk.battle {
		flag := int32(0)
		if active {
			flag = 1
		}
		packet = Numbers("MTg", a.FeverHaveTime, flag)
	}
	return packet + textPacket("Zd", fmt.Sprintf("Fever %s. Remaining %d:%02d:%02d. %s", state, left/3600, left/60%60, left%60, c.result))
}
