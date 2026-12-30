#pragma once
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <string>

#include <rack.hpp>

namespace tapefield {

/**
 * A knob that reads out something other than its position: a speed, a splice, a
 * repeat time. Rack puts getDisplayValueString() in the text field and reads it
 * back as a number, so that string must be the bare number; every word goes in
 * getUnit(), which only the tooltip and the menu show.
 *
 * What can be typed: the number shown, a formula, the number with a unit
 * ("250 ms", "-12 st"), a word where the knob has one ("stop"), or a percentage
 * of the knob's travel ("50%") when the readout does not say everything.
 */
struct ReadoutQuantity : rack::engine::ParamQuantity {
	/** Knob position to the number shown, and back. NAN means there is no such position. */
	virtual float shown(float knob) = 0;
	virtual float knobFor(float number) = 0;
	virtual std::string format(float number) {
		return rack::string::f("%.2f", number);
	}
	/** Everything after the number, including a leading space if it needs one. */
	virtual std::string words() = 0;
	/** A typed number in another unit, as the number shown. `text` is all that was typed. */
	virtual float convert(float number, const std::string& unit, const std::string& text) {
		(void) unit;
		(void) text;
		return number;
	}
	/** Text without a number. Returns NAN if it means nothing here. */
	virtual float knobForWord(const std::string& text) {
		(void) text;
		return NAN;
	}

	float getDisplayValue() override {
		return shown(getValue());
	}
	std::string getDisplayValueString() override {
		return format(rack::math::normalizeZero(shown(getValue())));
	}
	std::string getUnit() override {
		return words();
	}
	void setDisplayValue(float number) override {
		understood = true;
		setKnob(knobFor(number));
	}

	void setDisplayValueString(std::string s) override {
		if (s == getDisplayValueString())
			return; // Enter without a change must not round the knob
		understood = false;
		ParamQuantity::setDisplayValueString(s); // a number or a formula
		if (understood)
			return;

		std::string text = rack::string::lowercase(rack::string::trim(s));
		const float word = knobForWord(text);
		if (!std::isnan(word)) {
			setKnob(word);
			return;
		}
		const size_t plusMinus = text.find("+/-");
		if (plusMinus != std::string::npos)
			text.erase(plusMinus, 3);
		size_t at = text.find_first_of("0123456789");
		if (at == std::string::npos)
			return;
		if (at > 0 && text[at - 1] == '.')
			at--;
		if (at > 0 && (text[at - 1] == '-' || text[at - 1] == '+'))
			at--;
		char* end = NULL;
		const float number = std::strtof(text.c_str() + at, &end);
		while (*end == ' ')
			end++;
		if (*end == '%') {
			const float lo = getMinValue(), hi = getMaxValue();
			setKnob(lo < 0.f ? number / 100.f * hi : lo + number / 100.f * (hi - lo));
			return;
		}
		std::string unit;
		while (std::isalpha((unsigned char) *end))
			unit += *end++;
		setDisplayValue(convert(number, unit, text));
	}

protected:
	static bool has(const std::string& text, const char* part) {
		return text.find(part) != std::string::npos;
	}
	static float kilo(float number, const std::string& unit) {
		return !unit.empty() && unit[0] == 'k' ? number * 1000.f : number;
	}

private:
	bool understood = false;
	void setKnob(float knob) {
		if (!std::isnan(knob))
			setValue(knob); // clamps
	}
};

} // namespace tapefield
