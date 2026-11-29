function plugins_quorum_Libraries_Compute_Math_() {
    this.Floor$quorum_number = function (value) {
        return Math.floor(value);
    };

    this.Ceiling$quorum_number = function (value) {
        return Math.ceil(value);
    };

    this.Sine$quorum_number = function (value) {
        return Math.sin(value);
    };

    this.Cosine$quorum_number = function (value) {
        return Math.cos(value);
    };

    this.Tangent$quorum_number = function (value) {
        return Math.tan(value);
    };

    this.HyperbolicSine$quorum_number = function (value) {
        return (Math.pow(Math.E, value) - Math.pow(Math.E, -1 * value)) / 2.0;
    };

    this.HyperbolicCosine$quorum_number = function (value) {
        return (Math.pow(Math.E, value) + Math.pow(Math.E, -1 * value)) / 2.0;
    };

    this.HyperbolicTangent$quorum_number = function (value) {
        return this.HyperbolicSine$quorum_number(value) / this.HyperbolicCosine$quorum_number(value);
    };

    this.InverseSine$quorum_number = function (value) {
        return Math.asin(value);
    };

    this.InverseCosine$quorum_number = function (value) {
        return Math.acos(value);
    };

    this.InverseTangent$quorum_number = function (value) {
        return Math.atan(value);
    };

    this.InverseTangent$quorum_number$quorum_number = function (x, y) {
        return Math.atan2(y, x);
    };

    this.InverseHyperbolicSine$quorum_number = function (value) {
        if (value === -Math.Infinity) {
            return value;
        } else {
            return Math.log(value + Math.sqrt(value * value + 1));
        }
    };

    this.InverseHyperbolicCosine$quorum_number = function (value) {
        return Math.log(value + Math.sqrt(value * value - 1));
    };

    this.InverseHyperbolicTangent$quorum_number = function (value) {
        return Math.log((1+value)/(1-value)) / 2;
    };

    this.Logarithm$quorum_number = function (value) {
        // Math.log10 is exact for powers of 10, as Java's Math.log10;
        // dividing by Math.LN10 gave 2.9999999999999996 for 1000.
        return Math.log10(value);
    };

    this.NaturalLogarithm$quorum_number = function (value) {
        return Math.log(value);
    };

    this.SquareRoot$quorum_number = function (value) {
        return Math.sqrt(value);
    };

    this.Round$quorum_number = function (value) {
        // + 0 turns -0 into 0: Math.round(-0.4) is -0 in JavaScript, but
        // Java's Math.round gives a whole number, which is never -0.
        return Math.round(value) + 0;
    };

    this.RoundToNearestInteger$quorum_number = function (value) {
        let y = Math.floor(value);
        let d = value - y;
        if (d > 0.5) {
            if (y == -1.0) {
                return -0.0; // Preserve sign of operand
            }
            return y+1.0;
        }

        if (d < 0.5) {
            return y;
        }
        /* half way, round to even */
        let z =  parseInt(y);
        return (z & 1) == 0 ? y : y + 1.0;
    };

    this.RaiseToPower$quorum_number$quorum_number = function (value, power) {
        return Math.pow(value, power);
    };

    // e to a power, with exp rather than pow(e, power), as on Java
    this.RaiseNaturalNumberToPower$quorum_number = function (power) {
        return Math.exp(power);
    };

    this.DegreesToRadians$quorum_number = function (degrees) {
        return degrees * Math.PI / 180;
    };

    this.RadiansToDegrees$quorum_number = function (radians) {
        return 180 * radians  / Math.PI;
    };
}