package app

import (
	"context"
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/session"
	"strconv"
	"strings"
)

type moveStore interface {
	MoveCharacter(context.Context, character.Key, character.AccountID) (int32, error)
}

func (s *server) moveTask(db moveStore, e *session.Entry, allowed bool, args []string) string {
	p := s.accountActor(e, allowed)
	if p == nil {
		return ""
	}
	const usage = "usage: [movechar source-cdkey registration target-cdkey [reverse-registration]]"
	if len(args) < 3 || len(args) > 4 || len(args[0]) < 1 || len(args[0]) > 32 || len(args[2]) < 1 || len(args[2]) > 32 {
		return usage
	}
	if strings.EqualFold(args[0], args[2]) {
		return "source and destination accounts are identical"
	}
	reg, err := strconv.ParseUint(args[1], 10, 31)
	if err != nil {
		return usage
	}
	from := character.Key{Account: character.AccountID(args[0]), Registration: int32(reg)}
	back := character.Key{Account: character.AccountID(args[2]), Registration: -1}
	if len(args) == 4 {
		n, err := strconv.ParseUint(args[3], 10, 31)
		if err != nil {
			return usage
		}
		back.Registration = int32(n)
	}
	if s.table.Locked(args[0]) || s.table.Locked(args[2]) {
		return "MoveChar failed."
	}
	j := orderedJob{kind: jobMOVE_CHARACTER, key: from, second: back.Account}
	serial := e.ID.Serial
	var moved, returned int32
	var forward, reverse bool
	j.work = func(ctx context.Context) error {
		var err error
		moved, err = db.MoveCharacter(ctx, from, back.Account)
		if err != nil {
			return err
		}
		forward = true
		if back.Registration >= 0 && back.Registration != moved {
			returned, err = db.MoveCharacter(ctx, back, from.Account)
			reverse = err == nil
		}
		return err
	}
	j.done = func(error) {
		if forward {
			s.notifyCleanup(from, serial, false)
		}
		if reverse {
			s.notifyCleanup(back, serial, false)
		}
	}
	return s.accountTask(p, "movechar", j, func(error) string {
		switch {
		case !forward:
			return "MoveChar failed."
		case back.Registration < 0:
			return fmt.Sprintf("MoveChar success: %s registration=%d.", back.Account, moved)
		case back.Registration == moved:
			return fmt.Sprintf("MoveChar: moved to %s registration=%d; reverse registration refers to the character just moved.", back.Account, moved)
		case !reverse:
			return fmt.Sprintf("MoveChar: moved to %s registration=%d; reverse transfer failed.", back.Account, moved)
		default:
			return fmt.Sprintf("MoveChar success: %s registration=%d; %s registration=%d.", back.Account, moved, from.Account, returned)
		}
	})
}
