package app

import (
	"errors"
	"time"
)

// A pending close retains all earlier resources until the owner confirms completion.
type closeStep func() (done bool, err error)
type lifetime struct{ steps []closeStep }

func (l *lifetime) own(close closeStep) { l.steps = append(l.steps, close) }
func (l *lifetime) shutdown(wait func(time.Duration)) error {
	var first error
	for len(l.steps) > 0 {
		i := len(l.steps) - 1
		done, err := l.steps[i]()
		if err != nil && first == nil {
			first = err
		}
		if done {
			l.steps[i] = nil
			l.steps = l.steps[:i]
			continue
		}
		if err != nil {
			wait(time.Second)
		} else {
			wait(10 * time.Millisecond)
		}
	}
	return first
}
func withLifetime(run func(*lifetime) error, wait func(time.Duration)) (err error) {
	var l lifetime
	defer func() {
		if e := l.shutdown(wait); e != nil {
			err = errors.Join(err, e)
		}
	}()
	return run(&l)
}
