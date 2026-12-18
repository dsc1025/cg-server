package storage

import (
	"context"
	"database/sql"
	"errors"
	"strings"
	"time"
)

const (
	instanceName = "SHA2(CONCAT('cg-server:',DATABASE()),256)"
	takeInstance = "SELECT GET_LOCK(" + instanceName + ",0)"
	instanceID   = "SELECT CONNECTION_ID()"
	ownerID      = "SELECT IS_USED_LOCK(" + instanceName + ")"
)

type instanceKey struct{}

type Instance struct {
	conn *sql.Conn
	id   int64
	stop context.CancelFunc
	done chan struct{}
	lost chan error
}

func (g *Instance) Context(ctx context.Context) context.Context {
	return context.WithValue(ctx, instanceKey{}, g.id)
}

func (g *Instance) Lost() <-chan error { return g.lost }

func (g *Instance) Close() {
	g.stop()
	<-g.done
	// A named lock belongs to the physical session, not the pool.
	discard(g.conn)
	g.conn.Close()
}

func checkInstance(ctx context.Context, q interface {
	QueryRowContext(context.Context, string, ...any) *sql.Row
}, id int64) error {
	var owner sql.NullInt64
	if err := q.QueryRowContext(ctx, ownerID).Scan(&owner); err != nil {
		return err
	}
	if !owner.Valid || owner.Int64 != id {
		return ErrConflict
	}
	return nil
}

func (g *Instance) watch(ctx context.Context) {
	defer close(g.done)
	ticker := time.NewTicker(5 * time.Second)
	defer ticker.Stop()
	for {
		select {
		case <-ctx.Done():
			return
		case <-ticker.C:
			check, cancel := context.WithTimeout(ctx, 5*time.Second)
			err := checkInstance(check, g.conn, g.id)
			cancel()
			if err != nil {
				g.lost <- err
				return
			}
		}
	}
}

func (s *Store) StartInstance(ctx context.Context, server string) (*Instance, int64, error) {
	if server == "" || strings.TrimSpace(server) != server || strings.EqualFold(server, "movechar") {
		return nil, 0, errors.New("invalid gameservname")
	}
	ctx, cancel := context.WithTimeout(ctx, 15*time.Second)
	defer cancel()
	conn, err := s.db.Conn(ctx)
	if err != nil {
		return nil, 0, err
	}
	g := &Instance{conn: conn, done: make(chan struct{}), lost: make(chan error, 1)}
	started := false
	defer func() {
		if !started {
			discard(conn)
			conn.Close()
		}
	}()
	var acquired int
	if err = conn.QueryRowContext(ctx, takeInstance).Scan(&acquired); err != nil {
		return nil, 0, err
	}
	if acquired != 1 {
		return nil, 0, errors.New("已有游戏服务实例占用当前数据库")
	}
	if err = conn.QueryRowContext(ctx, instanceID).Scan(&g.id); err != nil {
		return nil, 0, err
	}
	count, err := s.recoverLocks(g.Context(ctx), server)
	if err != nil {
		return nil, 0, err
	}
	watch, stop := context.WithCancel(context.Background())
	g.stop = stop
	started = true
	go g.watch(watch)
	return g, count, nil
}

func (s *Store) recoverLocks(ctx context.Context, server string) (int64, error) {
	const filter = " WHERE CAST(l.ServerName AS BINARY)=CAST(? AS BINARY) AND l.RegistNumber>=0 AND l.LoginTime>0"
	var count int64
	err := s.transaction(ctx, func(tx *sql.Tx) error {
		result, err := tx.ExecContext(ctx, "DELETE l,i FROM tbl_lock l LEFT JOIN tbl_lock2 i ON i.CdKey=l.CdKey"+filter, server)
		if err != nil {
			return err
		}
		count, err = result.RowsAffected()
		return err
	})
	if err != nil {
		return 0, err
	}
	return count, nil
}
