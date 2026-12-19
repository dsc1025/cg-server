package game

import (
	"context"
	"errors"
	"fmt"
	"sync/atomic"
	"time"
)

type Phase uint8

const (
	Ships Phase = iota
	Accept
	Houses
	NPCEvents
	Upstream
	GuildReviews
	Results
	Walk
	PetMail
	Connections
	Battles
	SpawnNPC
	Dungeons
	Boxes
	WatchResults
	CollectBattles
	phaseCount
)

type Tick struct {
	Wall     time.Time
	Game     time.Time
	Draining bool
}

type Step func(Tick) error

// Loop runs on one owner. Only Drain may be called from another goroutine.
type Loop struct {
	steps    [phaseCount]Step
	offset   time.Duration
	lastNPC  uint32
	draining atomic.Bool
	active   atomic.Bool
}

func NewLoop(start time.Time, offset time.Duration, steps map[Phase]Step) (*Loop, error) {
	l := &Loop{offset: offset, lastNPC: uint32(start.Add(offset).UnixMicro())}
	for phase, step := range steps {
		if phase >= phaseCount || step == nil {
			return nil, errors.New("invalid game phase")
		}
		l.steps[phase] = step
	}
	return l, nil
}

func (l *Loop) Drain() { l.draining.Store(true) }

func (l *Loop) SetOffset(offset time.Duration) { l.offset = offset }

func (t Tick) GameTime() time.Time {
	if t.Game.IsZero() {
		return t.Wall
	}
	return t.Game
}

// Step advances one round. The caller drives further drain rounds until saves settle.
func (l *Loop) Step(now time.Time) error {
	return l.StepContext(context.Background(), now)
}

func (l *Loop) StepContext(ctx context.Context, now time.Time) error {
	if !l.active.CompareAndSwap(false, true) {
		return errors.New("game loop already advancing")
	}
	defer l.active.Store(false)
	tick := Tick{Wall: now, Game: now.Add(l.offset)}
	for phase, step := range l.steps {
		if err := ctx.Err(); err != nil {
			return err
		}
		if step == nil {
			continue
		}
		tick.Draining = l.draining.Load()
		p := Phase(phase)
		if tick.Draining && p != Results && p != Connections {
			continue
		}
		if p == SpawnNPC {
			micros := uint32(tick.Game.UnixMicro())
			if micros-l.lastNPC < 1000000 {
				continue
			}
			l.lastNPC = micros
		}
		if err := step(tick); err != nil {
			return fmt.Errorf("game phase %d: %w", p, err)
		}
	}
	return nil
}
