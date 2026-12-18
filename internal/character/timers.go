package character

import (
	"github.com/dsc1025/cg-server/internal/config"
	"time"
)

type Timers struct {
	Eat, Fever                                int32
	MaxHours, DailyHours, DailyFame, FameDays int32
}

func NewTimers(p config.Primary) Timers {
	t := Timers{MaxHours: max(1, p.Integer("fevermax", 6)), DailyHours: max(1, p.Integer("feveroneday", 1)), DailyFame: p.Integer("fameoneday", 800), FameDays: p.Integer("famemaxday", 6)}
	if t.DailyFame < 0 {
		t.DailyFame = 800
	}
	if t.FameDays < 0 {
		t.FameDays = 6
	}
	return t
}

func (s *State) InitializeFame(now int32) {
	if s.OtherFlags&1 != 0 {
		return
	}
	s.OtherFlags |= 1
	if s.FameGetTime != 0 {
		s.FameGetValue = 800
	}
	s.FameGetTime = now
}
func (s *State) UpdateFame(now int32) {
	if s.FameAutoDownTime == 0 {
		s.FameAutoDownTime = now + 7200
	} else if s.FameAutoDownTime < now {
		periods := uint32(now-s.FameAutoDownTime) / 7200
		if s.Fame > 99999 {
			s.Fame -= int32(periods * 2)
		}
		s.FameAutoDownTime += int32(periods+1) * 7200
	}
}

func (t Timers) Daily(s *State, at time.Time) int32 {
	now := int32(at.Unix())
	if s.FeverResetTime < 1 {
		s.FeverResetTime = now - 86401
	}
	h, m, sec := at.Clock()
	boundary := now - int32(h*3600+m*60+sec) + 21600
	if now < boundary {
		boundary -= 86400
	}
	var days int32
	if elapsed := boundary - s.FeverResetTime; elapsed > 0 {
		days = elapsed/86400 + 1
		s.FeverHaveTime += t.DailyHours * days * 3600
		s.FeverResetTime = now
		if limit := t.FameDays * t.DailyFame; s.FameGetValue < limit {
			s.FameGetValue = min(limit, s.FameGetValue+t.DailyFame*days)
		}
		s.OtherFlags &^= 4
	}
	s.FeverHaveTime = min(s.FeverHaveTime, t.MaxHours*3600)
	return days
}

const feverFlag = 1 << 8

func (t *Timers) Stop(s *State, now int32) bool {
	if t.Fever == 0 {
		return false
	}
	s.FeverHaveTime = max(0, min(t.Fever-now, t.MaxHours*3600))
	t.Fever = 0
	s.DataFlags1 &^= feverFlag
	return true
}
func (t *Timers) Active(s *State, now int32, resume bool) bool {
	if t.Fever > now {
		s.FeverHaveTime = t.Fever - now
		return true
	}
	t.Stop(s, now)
	if !resume || s.FeverHaveTime <= 0 {
		return false
	}
	s.DataFlags1 |= feverFlag
	s.FeverHaveTime = min(s.FeverHaveTime, t.MaxHours*3600)
	t.Fever = now + s.FeverHaveTime
	if t.Fever <= now {
		t.Stop(s, now)
		return false
	}
	return true
}
func (t *Timers) Consume(s *State, now, amount int32) (bool, error) {
	if amount < 0 {
		return false, ErrStatus
	}
	active := t.Active(s, now, false)
	s.FeverHaveTime -= amount
	if s.FeverHaveTime < 1 {
		s.FeverHaveTime = 0
		t.Fever = 0
		s.DataFlags1 &^= feverFlag
		return false, nil
	}
	if active {
		t.Fever = now + s.FeverHaveTime
	}
	return active, nil
}
func (t *Timers) Logout(s *State, now int32) {
	s.UpdateFame(now)
	s.EatTime = 0
	if t.Eat > 0 {
		s.EatTime = max(0, t.Eat-now)
	}
	if t.Fever != 0 {
		s.FeverHaveTime = max(0, min(t.Fever-now, t.MaxHours*3600))
		t.Fever = 0
	}
}
func rollLuck(luck, last *int32, now uint32, random func() uint32) error {
	const offset = 0xc517fa19
	a, b := uint32(*last)+offset, now+offset
	if a%0x278d00%0x34bc0/7200 == b%0x278d00%0x34bc0/7200 && a/0x278d00 == b/0x278d00 {
		return nil
	}
	if random == nil {
		return ErrStatus
	}
	for {
		v := uint64(random()) * 100
		if uint32(v) < 96 {
			continue
		}
		switch n := v >> 32; {
		case n >= 60:
			*luck = 1
		case n >= 30:
			*luck = 2
		case n >= 10:
			*luck = 3
		case n >= 3:
			*luck = 4
		default:
			*luck = 5
		}
		*last = int32(now)
		return nil
	}
}
func (l *Login) UpdateLuck(now uint32, random func() uint32) error {
	for i := 0; i < 5; i++ {
		if pet := l.Pets[i]; pet != nil {
			if err := rollLuck(&pet.Fields[16], &pet.Fields[37], now, random); err != nil {
				return err
			}
		}
	}
	return rollLuck(&l.State.Luck, &l.State.LastTimeSetLuck, now, random)
}
