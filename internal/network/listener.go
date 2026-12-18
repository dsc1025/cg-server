package network

import (
	"context"
	"errors"
	"net"
	"sync"
	"syscall"
	"time"
)

const BufferSize = 0x8000

type Config struct {
	Address, Upstream string
	NoDelay, Reuse    bool
	Slots             int
}
type Listener struct {
	cfg          Config
	socket       net.Listener
	incoming     chan net.Conn
	upstream     chan net.Conn
	disconnected chan struct{}
	failed       chan error
	dialFailed   chan error
	cancel       context.CancelFunc
	group        sync.WaitGroup
	once         sync.Once
}

func Listen(parent context.Context, c Config) (*Listener, error) {
	if c.Slots < 1 {
		return nil, errors.New("invalid fdnum")
	}
	ctx, cancel := context.WithCancel(parent)
	lc := net.ListenConfig{Control: func(_, _ string, r syscall.RawConn) error {
		var e error
		if err := r.Control(func(fd uintptr) { e = setReuse(fd, c.Reuse) }); err != nil {
			return err
		}
		return e
	}}
	socket, err := lc.Listen(ctx, "tcp4", c.Address)
	if err != nil {
		cancel()
		return nil, err
	}
	l := &Listener{cfg: c, socket: socket, incoming: make(chan net.Conn), upstream: make(chan net.Conn), disconnected: make(chan struct{}, 1), failed: make(chan error, 1), dialFailed: make(chan error, 1), cancel: cancel}
	l.group.Go(func() {
		for {
			conn, err := socket.Accept()
			if err != nil {
				if ctx.Err() == nil {
					l.failed <- err
				}
				return
			}
			if e := conn.(*net.TCPConn).SetNoDelay(c.NoDelay); e != nil {
				conn.Close()
				continue
			}
			select {
			case l.incoming <- conn:
			case <-ctx.Done():
				conn.Close()
				return
			}
		}
	})
	if c.Upstream != "" {
		l.group.Go(func() { l.connect(ctx, 120*time.Second) })
	}
	return l, nil
}
func (l *Listener) connect(ctx context.Context, interval time.Duration) {
	reported := false
	dialer := net.Dialer{Timeout: 10 * time.Second}
	for ctx.Err() == nil {
		conn, err := dialer.DialContext(ctx, "tcp4", l.cfg.Upstream)
		if err != nil && !reported && ctx.Err() == nil {
			select {
			case l.dialFailed <- err:
				reported = true
			default:
			}
		}
		if err == nil {
			reported = false
			select {
			case l.upstream <- conn:
			case <-ctx.Done():
				conn.Close()
				return
			}
			select {
			case <-ctx.Done():
				return
			case <-l.disconnected:
			}
		}
		timer := time.NewTimer(interval)
		select {
		case <-ctx.Done():
			timer.Stop()
			return
		case <-timer.C:
		}
	}
}
func (l *Listener) Incoming() <-chan net.Conn { return l.incoming }
func (l *Listener) Upstream() <-chan net.Conn { return l.upstream }
func (l *Listener) DialFailed() <-chan error  { return l.dialFailed }
func (l *Listener) Failed() <-chan error      { return l.failed }
func (l *Listener) Disconnected() {
	select {
	case l.disconnected <- struct{}{}:
	default:
	}
}
func (l *Listener) Address() string { return l.socket.Addr().String() }
func (l *Listener) Close()          { l.once.Do(func() { l.cancel(); l.socket.Close(); l.group.Wait() }) }
