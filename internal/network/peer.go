package network

import (
	"bytes"
	"io"
	"net"
	"sync"
	"sync/atomic"
)

type Peer struct {
	readFailed atomic.Bool
	conn       net.Conn
	read       chan []byte
	write      chan []byte
	closed     chan struct{}
	once       sync.Once
	group      sync.WaitGroup
	pending    atomic.Int64
}

func Open(conn net.Conn) *Peer {
	p := &Peer{conn: conn, read: make(chan []byte, 1), write: make(chan []byte, 32), closed: make(chan struct{})}
	p.group.Go(p.receive)
	p.group.Go(p.send)
	return p
}
func (p *Peer) receive() {
	defer close(p.read)
	buf := make([]byte, BufferSize)
	for {
		n, err := p.conn.Read(buf)
		if n > 0 {
			select {
			case p.read <- bytes.Clone(buf[:n]):
			case <-p.closed:
				return
			}
		}
		if err != nil {
			p.readFailed.Store(err != io.EOF)
			return
		}
	}
}
func (p *Peer) send() {
	defer p.Close()
	for {
		select {
		case <-p.closed:
			return
		case b := <-p.write:
			if writeAll(p.conn, b) != nil {
				return
			}
			p.pending.Add(-int64(len(b)))
		}
	}
}
func writeAll(w io.Writer, b []byte) error {
	for len(b) > 0 {
		n, e := w.Write(b)
		if e != nil {
			return e
		}
		if n <= 0 || n > len(b) {
			return io.ErrShortWrite
		}
		b = b[n:]
	}
	return nil
}
func (p *Peer) Input() <-chan []byte    { return p.read }
func (p *Peer) Closed() <-chan struct{} { return p.closed }
func (p *Peer) Pending() int64          { return p.pending.Load() }

// Queue is called by the single owner. In-flight bytes count toward the backlog.
func (p *Peer) Queue(b []byte) bool {
	select {
	case <-p.closed:
		return false
	default:
	}
	if len(b) == 0 || int64(len(b)) > BufferSize-p.pending.Load() {
		return false
	}
	p.pending.Add(int64(len(b)))
	select {
	case p.write <- bytes.Clone(b):
		return true
	default:
		p.pending.Add(-int64(len(b)))
		return false
	}
}
func (p *Peer) Close() { p.once.Do(func() { close(p.closed); p.conn.Close() }) }
func (p *Peer) Wait()  { p.group.Wait() }

func (p *Peer) ReadFailed() bool { return p.readFailed.Load() }
