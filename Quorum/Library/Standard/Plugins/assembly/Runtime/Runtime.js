/*
    Runs a Quorum program built for WebAssembly, in a web page or in Node.js.
    It has the functions that the program calls, which other platforms get from
    Runtime.c. When adding one, also add its name to WebAssemblyFunctions.txt.

    The program has to be beside this file, with the same name: Program.js runs
    Program.wasm.
*/
(function () {
    "use strict";
    const isWebPage = typeof document !== "undefined";
    const script = isWebPage ? document.currentScript.src : __filename;
    const program = script.replace(/\.js$/, ".wasm");

    function outputLine(line) {
        console.log(line);
        if (isWebPage) {
            const paragraph = document.createElement("p");
            paragraph.textContent = line;
            document.getElementById("output").append(paragraph);
        }
    }

    // Numbers from the smallest up to, but not including, the largest are
    // written out in full. Others have an exponent, such as 1.0E10.
    const SMALLEST_PLAIN_NUMBER = 0.001;
    const LARGEST_PLAIN_NUMBER = 10000000;

    // Writes a number exactly as Java does.
    function numberToText(value) {
        if (Number.isNaN(value)) {
            return "NaN";
        }
        const sign = value < 0 || Object.is(value, -0) ? "-" : "";
        const size = Math.abs(value);
        if (size === Infinity) {
            return sign + "Infinity";
        }
        if (size === 0 || (size >= SMALLEST_PLAIN_NUMBER && size < LARGEST_PLAIN_NUMBER)) {
            const plain = String(size);
            return sign + (plain.includes(".") ? plain : plain + ".0");
        }
        // JavaScript finds the fewest digits, as Java does, but Java always
        // writes at least two, such as 1.0E10.
        const shortest = size.toExponential();
        const written = shortest.includes(".") ? shortest : size.toExponential(1);
        const [digits, exponent] = written.split("e");
        return sign + digits + "E" + Number(exponent);
    }

    // Thrown to end the program after its error has been output.
    const PROGRAM_STOPPED = new Error("The program stopped.");

    // The program, once it has loaded.
    let instance;

    // How a text is kept in the program's memory: its size, then its
    // characters in UTF-16, two bytes for each piece.
    const TEXT_SIZE_BYTES = 4;
    const TEXT_PIECE_BYTES = 2;

    // Reads a text from the program's memory. Half of a pair by itself isn't a
    // character, so it becomes a question mark, as on Java.
    function readText(address) {
        const memory = new DataView(instance.exports.memory.buffer);
        const size = memory.getInt32(address, true);
        let text = "";
        for (let i = 0; i < size; i++) {
            const piece = address + TEXT_SIZE_BYTES + i * TEXT_PIECE_BYTES;
            text += String.fromCharCode(memory.getUint16(piece, true));
        }
        return text.replace(/\p{Surrogate}/gu, "?");
    }

    // ---- Calls that can be paused, for programs with tasks ----

    // The import that pauses a call. Programs that sleep or have tasks have it.
    const PAUSE_IMPORT = "Quorum_Pause_Call";
    // The import that starts a task. Only programs with tasks have it.
    const START_IMPORT = "Quorum_Start_Call";
    const canPause = typeof WebAssembly.Suspending === "function";

    // A page can only draw, and a timer can only go off, when no program is
    // running. So that tasks taking turns don't stop that, they take a break
    // after this many milliseconds.
    const LONGEST_WITHOUT_BREAK = 10;
    let lastBreak = performance.now();

    // The paused calls that wait for each signal, by the signal's address. Each
    // is a function that continues the call.
    const pausedCalls = new Map();
    let hasEnded = false;

    // Does some work after a break.
    const afterBreak = (function () {
        if (!isWebPage) {
            return setImmediate;
        }
        // A page's timers wait at least 4 milliseconds. A message doesn't.
        const channel = new MessageChannel();
        const waiting = [];
        channel.port1.onmessage = () => waiting.shift()();
        return (work) => {
            waiting.push(work);
            channel.port2.postMessage(null);
        };
    })();

    function needsBreak() {
        return performance.now() - lastBreak >= LONGEST_WITHOUT_BREAK;
    }

    function pauseCall(signal, milliseconds) {
        return new Promise((resolve) => {
            const calls = pausedCalls.get(signal) || new Set();
            pausedCalls.set(signal, calls);
            function wake() {
                clearTimeout(timer);
                calls.delete(wake);
                if (calls.size === 0 && pausedCalls.get(signal) === calls) {
                    pausedCalls.delete(signal);
                }
                // Once the program has ended, nothing continues.
                if (hasEnded) {
                    return;
                }
                if (!needsBreak()) {
                    resolve();
                    return;
                }
                afterBreak(() => {
                    lastBreak = performance.now();
                    if (!hasEnded) {
                        resolve();
                    }
                });
            }
            const timer = setTimeout(wake, milliseconds);
            calls.add(wake);
        });
    }

    // For browsers that can't pause a program. Only programs without tasks run
    // there, so nothing could send the signal.
    function waitWithoutPausing(signal, milliseconds) {
        const end = performance.now() + milliseconds;
        while (performance.now() < end) {
        }
    }

    function continueCalls(signal) {
        for (const wake of [...(pausedCalls.get(signal) || [])]) {
            wake();
        }
    }

    function startCall(start, thread, stack) {
        const call = WebAssembly.promising(instance.exports.__indirect_function_table.get(start));
        Promise.resolve().then(() => hasEnded ? undefined : call(thread, stack)).catch(endWithError);
    }

    const NO_FILE = -1;
    const READ_FILE = 0;
    const WRITE_NEW_FILE = 1;
    const WRITE_AT_END = 2;

    // Files in Node.js, which are on the computer.
    function makeComputerFiles() {
        const disk = require("fs");
        const flags = { [READ_FILE]: "r", [WRITE_NEW_FILE]: "w", [WRITE_AT_END]: "a" };

        // Does something that may not work, such as if the file isn't there.
        function attempt(work, otherwise) {
            try {
                return work();
            } catch (error) {
                return otherwise;
            }
        }
        return {
            getWorkingFolder: () => process.cwd(),
            open: (path, kind) => attempt(() => disk.openSync(path, flags[kind]), NO_FILE),
            read: (file, bytes) => attempt(() => disk.readSync(file, bytes), -1),
            write: (file, bytes) => attempt(() => disk.writeSync(file, bytes) === bytes.length, false),
            close: (file) => attempt(() => { disk.closeSync(file); return true; }, false),
            getSize: (path) => attempt(() => {
                const facts = disk.statSync(path);
                return facts.isFile() ? facts.size : NO_FILE;
            }, NO_FILE)
        };
    }

    // Files in a web page. It reads them from the website. It can't change the
    // website, so a file that's written is downloaded when it closes.
    function makeWebFiles() {
        const SUCCEEDED = 200;
        // Keeps each byte as one character, whose lowest 8 bits are the byte.
        const AS_BYTES = "text/plain; charset=x-user-defined";
        const opened = [];

        // Asks the website for a file, and waits for it. Returns undefined if
        // it isn't there.
        function request(method, path) {
            try {
                const asked = new XMLHttpRequest();
                asked.open(method, path, false);
                asked.overrideMimeType(AS_BYTES);
                asked.send();
                return asked.status === SUCCEEDED ? asked : undefined;
            } catch (error) {
                return undefined;
            }
        }

        function download(path, parts) {
            const address = URL.createObjectURL(new Blob(parts));
            const link = document.createElement("a");
            link.href = address;
            link.download = path.split("/").pop();
            document.body.append(link);
            link.click();
            link.remove();
            // Waits, so that the download isn't cut short.
            const ONE_MINUTE = 60000;
            setTimeout(() => URL.revokeObjectURL(address), ONE_MINUTE);
        }
        return {
            getWorkingFolder: () => window.location.origin,
            open(path, kind) {
                if (kind === WRITE_NEW_FILE || kind === WRITE_AT_END) {
                    return opened.push({ path: path, parts: [] }) - 1;
                }
                const found = kind === READ_FILE ? request("GET", path) : undefined;
                if (found === undefined) {
                    return NO_FILE;
                }
                const bytes = Uint8Array.from(found.responseText, (letter) => letter.charCodeAt(0));
                return opened.push({ bytes: bytes, place: 0 }) - 1;
            },
            read(file, bytes) {
                const from = opened[file];
                const part = from.bytes.subarray(from.place, from.place + bytes.length);
                bytes.set(part);
                from.place += part.length;
                return part.length;
            },
            write(file, bytes) {
                opened[file].parts.push(bytes.slice());
                return true;
            },
            close(file) {
                const closing = opened[file];
                opened[file] = undefined;
                if (closing.parts !== undefined) {
                    download(closing.path, closing.parts);
                }
                return true;
            },
            // Asks for the size without the file. If the website compresses the
            // file or doesn't say, it gets the file and counts.
            getSize(path) {
                const found = request("HEAD", path);
                if (found === undefined) {
                    return NO_FILE;
                }
                const size = found.getResponseHeader("Content-Length");
                if (size !== null && found.getResponseHeader("Content-Encoding") === null) {
                    return Number(size);
                }
                const whole = request("GET", path);
                return whole === undefined ? NO_FILE : whole.responseText.length;
            }
        };
    }
    const files = isWebPage ? makeWebFiles() : makeComputerFiles();

    // The address that undefined has.
    const UNDEFINED_ADDRESS = 0;

    const functions = {
        // Outputs an integer and ends the line.
        Quorum_Output_Integer(value) {
            outputLine(String(value));
        },

        // Outputs true or false and ends the line.
        Quorum_Output_Boolean(value) {
            outputLine(value === 0 ? "false" : "true");
        },

        // Outputs a number, written exactly as on Java, and ends the line.
        Quorum_Output_Number(value) {
            outputLine(numberToText(value));
        },

        // Outputs a text and ends the line. Undefined text is output as null,
        // as on Java.
        Quorum_Output_Text(address) {
            outputLine(address === UNDEFINED_ADDRESS ? "null" : readText(address));
        },

        // Writes a number exactly as Java does, in the program's memory. Text.c
        // calls this to make a text. Returns how many characters it wrote.
        Quorum_Write_Number(value, address) {
            const written = numberToText(value);
            const memory = new Uint8Array(instance.exports.memory.buffer, address, written.length);
            new TextEncoder().encodeInto(written, memory);
            return written.length;
        },

        // Reads a number such as -2.5E10 from the program's memory. Text.c has
        // already checked that it is one.
        Quorum_Read_Number(address, size) {
            const memory = new Uint8Array(instance.exports.memory.buffer, address, size);
            return Number(new TextDecoder().decode(memory));
        },

        // Divides integers and drops any fraction. "| 0" keeps 32 bits. The
        // program checks for dividing by zero first.
        Quorum_Divide_Integers(left, right) {
            return Math.trunc(left / right) | 0;
        },

        // Finds what is left after dividing integers.
        Quorum_Modulus_Integers(left, right) {
            return (left % right) | 0;
        },

        // Outputs an error from the garbage collector, and ends the program.
        // The message is in the program's memory.
        Quorum_Stop_With_Message(message, size) {
            const bytes = new Uint8Array(instance.exports.memory.buffer, message, size);
            outputLine("Error: " + new TextDecoder().decode(bytes));
            throw PROGRAM_STOPPED;
        },

        // The time now, for measuring how long a collection takes.
        Quorum_Get_Milliseconds() {
            return performance.now();
        },

        // These pause and continue the calls that run tasks. Threads.c says more.
        [PAUSE_IMPORT]: canPause ? new WebAssembly.Suspending(pauseCall) : waitWithoutPausing,
        Quorum_Continue_Calls: continueCalls,
        [START_IMPORT]: startCall,
        Quorum_Needs_Break: () => needsBreak() ? 1 : 0,

        // Fills memory with random bytes that nobody can guess. Returns 0 if there's
        // no safe source of them.
        Quorum_Fill_With_Random(address, size) {
            if (typeof crypto === "undefined" || !crypto.getRandomValues) {
                return 0;
            }
            crypto.getRandomValues(new Uint8Array(instance.exports.memory.buffer, address, size));
            return 1;
        },

        // The time now on the computer's clock.
        Quorum_Get_Clock_Microseconds() {
            return Date.now() * 1000;
        },

        // How many seconds the computer's time zone is ahead of UTC at a moment,
        // or 0 for one that's too far away for JavaScript.
        Quorum_Get_Zone_Offset(seconds) {
            // Reads the computer's clock as if it were UTC, and finds how far off it is.
            // getTimezoneOffset would round to a minute, which is wrong for old dates.
            const moment = new Date(seconds * 1000);
            const clock = new Date(0);
            clock.setUTCFullYear(moment.getFullYear(), moment.getMonth(), moment.getDate());
            clock.setUTCHours(moment.getHours(), moment.getMinutes(), moment.getSeconds());
            const offset = (clock - moment) / 1000;
            return Number.isNaN(offset) ? 0 : Math.round(offset);
        },

        // Opens a file, and returns a number for it, or -1 if it can't.
        // OpenFile.h has the same kinds.
        Quorum_Open_File(path, kind) {
            return files.open(readText(path), kind);
        },

        // Reads bytes from an open file. Returns how many, 0 at the end of the
        // file, or -1 if it can't.
        Quorum_Read_File(file, address, count) {
            return files.read(file, new Uint8Array(instance.exports.memory.buffer, address, count));
        },

        // Writes bytes to an open file. Returns whether it could.
        Quorum_Write_File(file, address, count) {
            return files.write(file, new Uint8Array(instance.exports.memory.buffer, address, count)) ? 1 : 0;
        },

        // Closes a file. Returns whether it could.
        Quorum_Close_File(file) {
            return files.close(file) ? 1 : 0;
        },

        // A file's size in bytes, or -1 if it isn't there.
        Quorum_Get_File_Size(path) {
            return files.getSize(readText(path));
        },

        // Writes the folder that paths start from, and returns how many pieces
        // it has.
        Quorum_Get_Working_Folder(address, room) {
            const folder = files.getWorkingFolder().slice(0, room);
            const memory = new DataView(instance.exports.memory.buffer);
            for (let i = 0; i < folder.length; i++) {
                memory.setUint16(address + i * TEXT_PIECE_BYTES, folder.charCodeAt(i), true);
            }
            return folder.length;
        },

        // Ends the program, as SystemHelper's Exit does.
        Quorum_Exit_Program(code) {
            if (!isWebPage) {
                process.exitCode = code;
            }
            throw PROGRAM_STOPPED;
        },

        // Writes the languages that the person prefers, with commas between
        // them, and returns how many pieces that takes.
        Quorum_Get_Languages(address, room) {
            const known = typeof navigator === "undefined" ? [] : navigator.languages || [];
            const languages = known.join(",").slice(0, room);
            const memory = new DataView(instance.exports.memory.buffer);
            for (let i = 0; i < languages.length; i++) {
                memory.setUint16(address + i * TEXT_PIECE_BYTES, languages.charCodeAt(i), true);
            }
            return languages.length;
        },

        // Outputs how much memory the program used, as Collector.c does.
        Quorum_Output_Memory_Use(inUse, mostInUse, fromPlatform, totalMade, collections, longestPause) {
            outputLine("Memory in use at the end: " + inUse + " bytes");
            outputLine("Most memory in use: " + mostInUse + " bytes");
            outputLine("Memory from the platform: " + fromPlatform + " bytes");
            outputLine("Memory made in total: " + totalMade + " bytes");
            outputLine("Collections: " + collections);
            outputLine("Longest pause: " + longestPause.toFixed(3) + " milliseconds");
        }
    };

    function load() {
        const imports = { env: functions };
        if (isWebPage) {
            // Compiles the program while it's still downloading.
            return WebAssembly.instantiateStreaming(fetch(program), imports);
        }
        return WebAssembly.instantiate(require("fs").readFileSync(program), imports);
    }

    // Only programs built with REPORT_MEMORY have this.
    function reportMemory() {
        if (instance !== undefined && instance.exports.Quorum_Report_Memory) {
            instance.exports.Quorum_Report_Memory();
        }
    }

    // Ends the program, so that no task continues and no timer is left.
    function end() {
        hasEnded = true;
        for (const calls of pausedCalls.values()) {
            calls.forEach((wake) => wake());
        }
    }

    function endWithError(error) {
        if (hasEnded) {
            return;
        }
        end();
        if (error === PROGRAM_STOPPED) {
            reportMemory();
            return;
        }
        outputLine("The program could not run: " + error.message);
        if (!isWebPage) {
            process.exitCode = 1;
        }
    }

    // Runs main. If the program can pause, this gives a promise.
    function runMain(loaded) {
        instance = loaded.instance;
        const imports = WebAssembly.Module.imports(loaded.module).map((found) => found.name);
        if (!canPause && imports.includes(START_IMPORT)) {
            throw new Error("This browser is too old for programs with tasks. Please use a newer one.");
        }
        if (!canPause || !imports.includes(PAUSE_IMPORT)) {
            return instance.exports.main();
        }
        return WebAssembly.promising(instance.exports.main)();
    }

    load().then(runMain).then(function (exitCode) {
        if (hasEnded) {
            return;
        }
        if (!isWebPage) {
            process.exitCode = exitCode;
        }
        end();
        reportMemory();
    }).catch(endWithError);
})();
