/*
	Button - a small library for Arduino to handle button debouncing
	
	MIT licensed.
*/

#include "Button.h"
#include <Arduino.h>

Button::Button(uint8_t pin, uint16_t _delay)
:  _pin(pin)
,  _delay(_delay)
,  _state(HIGH)
,  _ignore_until(0)
,  _has_changed(false)
, _change_time(0)
{
}

void Button::begin()
{
	pinMode(_pin, INPUT_PULLUP);
}

// 
// public methods
// 

bool Button::read()
{
	int tmp_pin_state = digitalRead(_pin);
	
	// ignore pin changes until after this delay time
	if (_ignore_until > millis())
	{
		// ignore any changes during this period
	}
	
	// pin has changed 
	else if (tmp_pin_state != _state)
	{
		// Button has potentially changed state
        if (_change_time == 0)
        {
            // Start timing the change
            _change_time = millis();
        }
		else if (millis() - _change_time >= 300)
        {
            // Button has held the new state for 500 ms
			_state = !_state;
            _has_changed = true;
            _change_time = 0; // Reset the timer
			_ignore_until = millis() + _delay;
        }
		
	}
	else if (tmp_pin_state == _state)
	{
		_change_time = 0;
	}
	
	return _state;
}

// has the button been toggled from on -> off, or vice versa
bool Button::toggled()
{
	read();
	return has_changed();
}

// mostly internal, tells you if a button has changed after calling the read() function
bool Button::has_changed()
{
	if (_has_changed == true)
	{
		_has_changed = false;
		return true;
	}
	return false;
}

// has the button gone from off -> on
bool Button::pressed()
{
	if (read() == PRESSED && has_changed() == true)
		return true;
	else
		return false;
}

// has the button gone from on -> off
bool Button::released()
{
	if (read() == RELEASED && has_changed() == true)
		return true;
	else
		return false;
}
