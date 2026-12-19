package app

import (
	"fmt"

	"github.com/dsc1025/cg-server/internal/game"
)

func (s *server) houseWindow(p *link, v *player, n *game.NPC, now int64) string {
	const month, day = 0x4f1a00, 0x34bc0
	duration := s.cfg.setup.Numbers["housetime"]
	c, offer, busy := s.world.HouseStatus(n, &v.login, now, duration)
	msg := s.cfg.messages
	seq := int32(1)
	text := msg[861]
	switch {
	case busy:
		text = msg[885]
	case offer:
		unit, key := int32(60), int32(878)
		if duration > month {
			unit, key = month, 876
		} else if duration > day {
			unit, key = day, 877
		}
		period := fmt.Sprintf(msg[key], duration/unit)
		text = fmt.Sprintf(msg[858], period)
		if len(period) >= 128 || len(text) >= 512 {
			return ""
		}
		return npcWindow(p, v, n, 0, 12, 0, 8, text, 4)
	case c.Identifier == "" || int64(c.Expires) <= now:
	case c.Account != v.login.State.CDKey || c.Registration != v.login.State.Registration:
		seq = 9
		text = fmt.Sprintf(msg[867], c.Character)
	default:
		seq = 5
		seconds := int64(c.Expires) - now
		unit, next, key := int64(60), int64(1), int32(872)
		if seconds >= month {
			unit, next, key = month, day, 870
		} else if seconds >= day {
			unit, next, key = day, 60, 871
		}
		remaining := fmt.Sprintf(msg[key], seconds/unit, seconds%unit/next)
		if len(remaining) >= 128 {
			return ""
		}
		text = fmt.Sprintf(msg[887], c.Character, remaining)
	}
	if len(text) >= 512 {
		return ""
	}
	return npcWindow(p, v, n, 0, 1, seq, 0, text, 1)
}
