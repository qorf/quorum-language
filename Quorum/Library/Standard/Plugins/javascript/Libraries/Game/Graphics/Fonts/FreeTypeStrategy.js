function plugins_quorum_Libraries_Game_Graphics_Fonts_FreeTypeStrategy_(quorumFont) {
	if (!plugins_quorum_Libraries_Game_Graphics_Fonts_FreeTypeStrategy_.initialized_plugins_quorum_Libraries_Game_Graphics_Fonts_FreeTypeStrategy_) {
		// Static initializer for the class.

		//Run main() which initializes FreeType
		var main_return = Module.cwrap('main', 'number');
		main_return();

		// Plug-In loaded = true
		plugins_quorum_Libraries_Game_Graphics_Fonts_FreeTypeStrategy_.initialized_plugins_quorum_Libraries_Game_Graphics_Fonts_FreeTypeStrategy_ = true;
	}

	var color = null;
	this.me_ = quorumFont;

	this.LoadFontNative$quorum_Libraries_System_File = function (file) {
		// NYI
	};

	// faceIndex picks the face of a font collection, from 0. The style is
	// not used in the browser.
	this.LoadFontNative$quorum_text$quorum_integer$quorum_text = function (fontName, faceIndex, style) {

		var loadFontNativeC = Module.cwrap('LoadFontC', 'number', ['string', 'number']);
		var loadFontNativeResult = loadFontNativeC("fonts/" + fontName + ".otf", faceIndex);
		if (loadFontNativeResult == 1) {
			// error loading font as ttf try otf
		    loadFontNativeResult = loadFontNativeC("fonts/" + fontName + ".ttf", faceIndex);
			// no ttf or otf loading failed
			if (loadFontNativeResult == 1) {
				console.log('Error loading font:' + fontName);
			}
		}

		this.SetSizeNative$quorum_integer(this.me_.GetSize());
		if (this.me_.GetAngle() != 0)
			this.SetAngleNative$quorum_number(this.me_.GetAngle());
	};

	this.IsFontAvailable$quorum_text = function (fontName) {
		// NYI
		return true;
	};

	this.SetSizeNative$quorum_integer = function (size) {
		var SetSizeC = Module.cwrap('SetSizeC', null, ['number']);
		SetSizeC(size);
	};

	this.SetAngleNative$quorum_number = function (angle) {
		var SetAngleC = Module.cwrap('SetAngleC', null, ['number']);
		SetAngleC(angle / 180 * Math.PI);
	};

	this.SetColorNative$quorum_Libraries_Game_Graphics_Color = function (newColor) {
		color = newColor;
	};

	this.GetColor = function () {
		return color;
	};

	this.DisposeNative = function () {
		// The shaper holds a reference to the face, so it goes first.
		Module.cwrap('DisposeShaperC', null, [])();
		var DisposeC = Module.cwrap('DisposeC', null, null);
		DisposeC();
	};

	this.GetGlyphNative$quorum_text = function (character) {
		// Create glyph
		var glyph = new quorum_Libraries_Game_Graphics_Glyph_();
		this.SetSizeNative$quorum_integer(this.me_.GetSize());
		// Load character into FreeType
		// The whole code point, so characters above U+FFFF load too.
		var loadChar = Module.cwrap('loadCharC', 'number', ['number']);
		var loadCharResult = loadChar(character.codePointAt(0));
		if (loadCharResult == 1) {
			// error loading glyph
			console.log('Error loading glyph.');
		}

		// Create data array for glyph metrics (7 * 4 bytes = 28 bytes)
		var offset = Module._malloc(28);

		// Setup call to getBitmapData from WASM module
		var getBitmapData = Module.cwrap('getBitmapDataC', 'number', ['number']);

		// Pass array pointer to getBitmapData
		getBitmapData(offset);

		// Create array and copy glyph metrics into it
		var bitmapData = [];
		bitmapData[0] = Module.getValue(offset, 'i32'); //glyph->bitmap_left;
		bitmapData[1] = Module.getValue(offset + 4, 'i32'); //glyph->bitmap_top;
		bitmapData[2] = Module.getValue(offset + 8, 'i32'); //glyph->bitmap.rows;
		bitmapData[3] = Module.getValue(offset + 12, 'i32'); //glyph->bitmap.width;
		bitmapData[4] = Module.getValue(offset + 16, 'i32'); //glyph->advance.x;
		bitmapData[5] = Module.getValue(offset + 20, 'i32'); //glyph->advance.y;
		bitmapData[6] = Module.getValue(offset + 24, 'i32'); //glyph->bitmap.pitch;

		// Free allocated memory
		Module._free(offset);

		// Calculate size of byte array for bitmap pixel buffer
		// size = |pitch|*rows
		var size = bitmapData[6];
		if (size < 0)
			size = -size;
		size *= bitmapData[2];

		// Allocate memory on Emscripten heap
		let num_bytes = size;
		let dataPtr = Module._malloc(num_bytes);
		let dataHeap = new Uint8Array(Module.HEAPU8.buffer, dataPtr, num_bytes);

		// Call WASM function
		var getBitmap = Module.cwrap('getBitmapC', null, ['number', 'number']);
		getBitmap(dataHeap.byteOffset, num_bytes);
		dataHeap = new Uint8Array(Module.HEAPU8.buffer, dataPtr, num_bytes);
		// Get data from Emscripten heap
		let bitmapBuffer = new Uint8Array(dataHeap.buffer, dataHeap.byteOffset, num_bytes);

		if (character != ' ') {
                        var rgbaBuffer = new Uint8Array(num_bytes * 4);
                        for (var i = 0; i < rgbaBuffer.length; i += 4)
                        {
                            rgbaBuffer[i] = 255;
                            rgbaBuffer[i + 1] = 255;
                            rgbaBuffer[i + 2] = 255;
                            rgbaBuffer[i + 3] = bitmapBuffer[i / 4];
                        }
                    
			// Create Alpha pixel map
			var pixmap = new quorum_Libraries_Game_Graphics_PixelMap_();
			var map = pixmap.plugin_;
			var format = new quorum_Libraries_Game_Graphics_Format_();
			format.SetValue$quorum_integer(format.Get_Libraries_Game_Graphics_Format__RGBA8888_());
			map.LoadFromByteBuffer(rgbaBuffer, bitmapData[3], bitmapData[2], format);

			// Create texture
			var texture = new quorum_Libraries_Game_Graphics_Texture_();
			texture.LoadFromPixelMap$quorum_Libraries_Game_Graphics_PixelMap(pixmap);

			// Create color
			var c = new quorum_Libraries_Game_Graphics_Color_();
			c.SetColor$quorum_number$quorum_number$quorum_number$quorum_number(color.GetRed(), color.GetGreen(), color.GetBlue(), color.GetAlpha());
			texture.plugin_.fontColor = c;

			// Create texture region
			var region = new quorum_Libraries_Game_Graphics_TextureRegion_();
			region.LoadTextureRegion$quorum_Libraries_Game_Graphics_Texture(texture);

			glyph.texture = region;
		} else {
			glyph.texture = null;
		}

		//glyph.Set_Libraries_Game_Graphics_Glyph__texture_(plugins_quorum_Libraries_Game_Graphics_Fonts_FreeTypeStrategy_.testDrawable);
		glyph.Set_Libraries_Game_Graphics_Glyph__horizontalAdvance_(bitmapData[4] >> 6);
		glyph.Set_Libraries_Game_Graphics_Glyph__verticalAdvance_(bitmapData[5] >> 6);
		glyph.Set_Libraries_Game_Graphics_Glyph__lengthToGlyph_(bitmapData[0]);
		glyph.Set_Libraries_Game_Graphics_Glyph__heightFromBaseLine_(bitmapData[1]);

        // Free allocated memory
        Module._free(dataHeap.byteOffset);

		return glyph;
	};

	this.GetBorderedGlyphNative$quorum_text = function (character) {
    		// Create glyph
    		var glyph = new quorum_Libraries_Game_Graphics_Glyph_();
    		this.SetSizeNative$quorum_integer(this.me_.GetSize());
    		// Load character into FreeType
    		// The whole code point, so characters above U+FFFF load too.
    		var loadChar = Module.cwrap('loadSDFCharC', 'number', ['number']);
    		var loadCharResult = loadChar(character.codePointAt(0));
    		if (loadCharResult == 1) {
    			// error loading glyph
    			console.log('Error loading glyph.');
    		}

    		// Create data array for glyph metrics (7 * 4 bytes = 28 bytes)
    		var offset = Module._malloc(28);

    		// Setup call to getBitmapData from WASM module
    		var getBitmapData = Module.cwrap('getBitmapDataC', 'number', ['number']);

    		// Pass array pointer to getBitmapData
    		getBitmapData(offset);

    		// Create array and copy glyph metrics into it
    		var bitmapData = [];
    		bitmapData[0] = Module.getValue(offset, 'i32'); //glyph->bitmap_left;
    		bitmapData[1] = Module.getValue(offset + 4, 'i32'); //glyph->bitmap_top;
    		bitmapData[2] = Module.getValue(offset + 8, 'i32'); //glyph->bitmap.rows;
    		bitmapData[3] = Module.getValue(offset + 12, 'i32'); //glyph->bitmap.width;
    		bitmapData[4] = Module.getValue(offset + 16, 'i32'); //glyph->advance.x;
    		bitmapData[5] = Module.getValue(offset + 20, 'i32'); //glyph->advance.y;
    		bitmapData[6] = Module.getValue(offset + 24, 'i32'); //glyph->bitmap.pitch;

    		// Free allocated memory
    		Module._free(offset);

    		// Calculate size of byte array for bitmap pixel buffer
    		// size = |pitch|*rows
    		var size = bitmapData[6];
    		if (size < 0)
    			size = -size;
    		size *= bitmapData[2];

    		// Allocate memory on Emscripten heap
    		let num_bytes = size;
    		let dataPtr = Module._malloc(num_bytes);
    		let dataHeap = new Uint8Array(Module.HEAPU8.buffer, dataPtr, num_bytes);

    		// Call WASM function
    		var getBitmap = Module.cwrap('getBitmapC', null, ['number', 'number']);
    		getBitmap(dataHeap.byteOffset, num_bytes);
    		dataHeap = new Uint8Array(Module.HEAPU8.buffer, dataPtr, num_bytes);
    		// Get data from Emscripten heap
    		let bitmapBuffer = new Uint8Array(dataHeap.buffer, dataHeap.byteOffset, num_bytes);

    		if (character != ' ') {
                            var rgbaBuffer = new Uint8Array(num_bytes * 4);
                            for (var i = 0; i < rgbaBuffer.length; i += 4)
                            {
                                rgbaBuffer[i] = 255;
                                rgbaBuffer[i + 1] = 255;
                                rgbaBuffer[i + 2] = 255;
                                rgbaBuffer[i + 3] = bitmapBuffer[i / 4];
                            }

    			// Create Alpha pixel map
    			var pixmap = new quorum_Libraries_Game_Graphics_PixelMap_();
    			var map = pixmap.plugin_;
    			var format = new quorum_Libraries_Game_Graphics_Format_();
    			format.SetValue$quorum_integer(format.Get_Libraries_Game_Graphics_Format__RGBA8888_());
    			map.LoadFromByteBuffer(rgbaBuffer, bitmapData[3], bitmapData[2], format);

    			// Create texture
    			var texture = new quorum_Libraries_Game_Graphics_Texture_();
    			texture.LoadFromPixelMap$quorum_Libraries_Game_Graphics_PixelMap(pixmap);

    			// Create color
    			var c = new quorum_Libraries_Game_Graphics_Color_();
    			c.SetColor$quorum_number$quorum_number$quorum_number$quorum_number(color.GetRed(), color.GetGreen(), color.GetBlue(), color.GetAlpha());
    			texture.plugin_.fontColor = c;

    			// Create texture region
    			var region = new quorum_Libraries_Game_Graphics_TextureRegion_();
    			region.LoadTextureRegion$quorum_Libraries_Game_Graphics_Texture(texture);

    			glyph.texture = region;
    		} else {
    			glyph.texture = null;
    		}

    		//glyph.Set_Libraries_Game_Graphics_Glyph__texture_(plugins_quorum_Libraries_Game_Graphics_Fonts_FreeTypeStrategy_.testDrawable);
    		glyph.Set_Libraries_Game_Graphics_Glyph__horizontalAdvance_(bitmapData[4] >> 6);
    		glyph.Set_Libraries_Game_Graphics_Glyph__verticalAdvance_(bitmapData[5] >> 6);
    		glyph.Set_Libraries_Game_Graphics_Glyph__lengthToGlyph_(bitmapData[0]);
    		glyph.Set_Libraries_Game_Graphics_Glyph__heightFromBaseLine_(bitmapData[1]);

            // Free allocated memory
            Module._free(dataHeap.byteOffset);

    		return glyph;
    	};

	// Shapes a text with HarfBuzz into a ShapedText: the font's glyphs for
	// it, left to right, with each one's advance and offset in pixels. The
	// browser has one FreeType face for every font, so the shaper is made
	// again each time, for the face loaded now.
	// Shapes the part of value from start, length characters long, with the
	// rest as context. Character positions count from the start of value.
	this.ShapeNative$quorum_text$quorum_integer$quorum_integer$quorum_integer$quorum_text$quorum_text = function (value, start, length, direction, language, features) {
		var GLYPH_SIZE = 6;
		var UNITS_PER_PIXEL = 64.0;
		this.SetSizeNative$quorum_integer(this.me_.GetSize());
		Module.cwrap('DisposeShaperC', null, [])();
		if (Module.cwrap('CreateShaperC', 'number', [])() != 0)
			throw new Error("HarfBuzz could not shape text with this font.");

		var shapeC = Module.cwrap('ShapeC', 'number', ['number', 'number', 'number', 'number', 'number', 'string', 'string', 'number', 'number']);
		var textPointer = Module._malloc(Math.max(value.length, 1) * 2);
		// UTF-16 units, low byte first, as WebAssembly stores them. The build
		// exports only HEAPU8 and getValue from the heap.
		for (var i = 0; i < value.length; i++) {
			var unit = value.charCodeAt(i);
			Module.HEAPU8[textPointer + i * 2] = unit & 0xFF;
			Module.HEAPU8[textPointer + i * 2 + 1] = unit >> 8;
		}

		var room = value.length * 2 + 16;
		var resultPointer = Module._malloc(room * GLYPH_SIZE * 4);
		var count = shapeC(textPointer, value.length, start, length, direction, language, features, resultPointer, room * GLYPH_SIZE);
		if (count < 0) {
			Module._free(resultPointer);
			room = -count;
			resultPointer = Module._malloc(room * GLYPH_SIZE * 4);
			count = shapeC(textPointer, value.length, start, length, direction, language, features, resultPointer, room * GLYPH_SIZE);
		}

		var shaped = new quorum_Libraries_Game_Graphics_ShapedText_();
		shaped.SetText$quorum_text(value);
		for (var g = 0; g < count; g++) {
			var at = resultPointer + g * GLYPH_SIZE * 4;
			shaped.AddGlyph$quorum_integer$quorum_integer$quorum_number$quorum_number$quorum_number$quorum_number(
				Module.getValue(at, 'i32'), Module.getValue(at + 4, 'i32'),
				Module.getValue(at + 8, 'i32') / UNITS_PER_PIXEL, Module.getValue(at + 12, 'i32') / UNITS_PER_PIXEL,
				Module.getValue(at + 16, 'i32') / UNITS_PER_PIXEL, Module.getValue(at + 20, 'i32') / UNITS_PER_PIXEL);
		}
		Module._free(textPointer);
		Module._free(resultPointer);
		return shaped;
	};

	// A glyph by its number from ShapeNative, with its image as a texture: a
	// signed distance field if bordered. A glyph with no image, such as a
	// space, has no texture.
	this.GetGlyphByNumberNative$quorum_integer$quorum_boolean = function (glyphNumber, bordered) {
		// What loadGlyphC and loadSDFGlyphC return when they fail.
		var GLYPH_LOAD_FAILED = 1;
		// Where getBitmapDataC puts the bitmap's rows and width.
		var BITMAP_ROWS_INDEX = 2;
		var BITMAP_WIDTH_INDEX = 3;
		var glyph = new quorum_Libraries_Game_Graphics_Glyph_();
		this.SetSizeNative$quorum_integer(this.me_.GetSize());
		var loadGlyph = Module.cwrap('loadGlyphC', 'number', ['number']);
		var loadSDFGlyph = Module.cwrap('loadSDFGlyphC', 'number', ['number']);
		var loaded = false;
		// True when a bordered glyph is loaded plain, which is right only for one with no image.
		var plainInsteadOfBordered = false;
		if (bordered) {
			loaded = loadSDFGlyph(glyphNumber) != GLYPH_LOAD_FAILED;

			/*
			FreeType makes no signed distance field for a glyph with no
			outline, such as a space. Its plain load still gives the
			glyph's advance and position, and its image is empty, so it
			gets no texture.
			*/
			if (!loaded) {
				loaded = loadGlyph(glyphNumber) != GLYPH_LOAD_FAILED;
				plainInsteadOfBordered = true;
			}
		} else
			loaded = loadGlyph(glyphNumber) != GLYPH_LOAD_FAILED;

		// Glyph metrics: 7 numbers of 4 bytes, as getBitmapDataC writes them.
		var offset = Module._malloc(28);
		Module.cwrap('getBitmapDataC', 'number', ['number'])(offset);
		var bitmapData = [];
		for (var i = 0; i < 7; i++)
			bitmapData[i] = Module.getValue(offset + i * 4, 'i32');
		Module._free(offset);

		var width = bitmapData[BITMAP_WIDTH_INDEX];
		var rows = bitmapData[BITMAP_ROWS_INDEX];
		if (plainInsteadOfBordered && width > 0 && rows > 0)
			loaded = false;
		if (!loaded)
			throw new Error('Could not load glyph number ' + glyphNumber + ' from this font.');

		if (width > 0 && rows > 0) {
			var size = Math.abs(bitmapData[6]) * rows;
			var dataPointer = Module._malloc(size);
			Module.cwrap('getBitmapC', null, ['number', 'number'])(dataPointer, size);
			var bitmapBuffer = new Uint8Array(Module.HEAPU8.buffer, dataPointer, size);

			var rgbaBuffer = new Uint8Array(size * 4);
			for (var j = 0; j < rgbaBuffer.length; j += 4) {
				rgbaBuffer[j] = 255;
				rgbaBuffer[j + 1] = 255;
				rgbaBuffer[j + 2] = 255;
				rgbaBuffer[j + 3] = bitmapBuffer[j / 4];
			}
			Module._free(dataPointer);

			var pixmap = new quorum_Libraries_Game_Graphics_PixelMap_();
			var format = new quorum_Libraries_Game_Graphics_Format_();
			format.SetValue$quorum_integer(format.Get_Libraries_Game_Graphics_Format__RGBA8888_());
			pixmap.plugin_.LoadFromByteBuffer(rgbaBuffer, width, rows, format);

			var texture = new quorum_Libraries_Game_Graphics_Texture_();
			texture.LoadFromPixelMap$quorum_Libraries_Game_Graphics_PixelMap(pixmap);
			var c = new quorum_Libraries_Game_Graphics_Color_();
			c.SetColor$quorum_number$quorum_number$quorum_number$quorum_number(color.GetRed(), color.GetGreen(), color.GetBlue(), color.GetAlpha());
			texture.plugin_.fontColor = c;

			var region = new quorum_Libraries_Game_Graphics_TextureRegion_();
			region.LoadTextureRegion$quorum_Libraries_Game_Graphics_Texture(texture);
			glyph.texture = region;
		} else {
			glyph.texture = null;
		}

		glyph.Set_Libraries_Game_Graphics_Glyph__horizontalAdvance_(bitmapData[4] >> 6);
		glyph.Set_Libraries_Game_Graphics_Glyph__verticalAdvance_(bitmapData[5] >> 6);
		glyph.Set_Libraries_Game_Graphics_Glyph__lengthToGlyph_(bitmapData[0]);
		glyph.Set_Libraries_Game_Graphics_Glyph__heightFromBaseLine_(bitmapData[1]);
		return glyph;
	};

	this.GetKerning$quorum_text$quorum_text = function (currentCharacter, nextCharacter) {
		var GetKerningC = Module.cwrap('GetKerningC', 'number', ['number', 'number']);
		return GetKerningC(currentCharacter.codePointAt(0), nextCharacter.codePointAt(0));
	};

	this.FinishedLoading = function () {
		return true;
	};

	this.LoadImageSheet$Libraries_Game_Graphics_Fonts_FontImageSheet = function (imageSheet) {
		// NYI
	};

	this.LoadImageSheet$quorum_Libraries_Game_Graphics_Fonts_FontImageSheet$quorum_boolean = function (imageSheet, sdf) {
	    // NOTE: For now, we ignore the SDF value. It isn't implemented for the web yet.

		// Image Sheet Row
		// The end of the row is the last image that appears on this row, or
		// 256 if this is the last row.
		// The height is the height of the tallest image in this row.
		class ImageSheetRow {
			constructor(height, endOfRow) {
				this.height = height;
				this.endOfRow = endOfRow;
			}
		}
		// Texture Region Data
		class TextureRegionData {
			constructor(x, y, width, height) {
				this.x = x;
				this.y = y;
				this.width = width;
				this.height = height;
			}
		}

		var texture = imageSheet.Get_Libraries_Game_Graphics_Fonts_FontImageSheet__imageSheet_();
		var table = new quorum_Libraries_Containers_Array_();
		table = imageSheet.Get_Libraries_Game_Graphics_Fonts_FontImageSheet__glyphTable_();

		var currentData = [];
		var pixels = [];
		var glyphs = [];
		var regionData = [];
		var rows = []; // Should change to queue since rows.shift() is O(n)

		// How much padding there should be between symbols on the ImageSheet.
		var padding = 1;

		var graphics = plugins_quorum_Libraries_Game_GameStateManager_.GetActiveGameInfo().nativeGraphics;
		var maxSize = graphics.glGetIntegerv(graphics.gl.MAX_TEXTURE_SIZE);

		var rowHeight = padding;
		var rowWidth = padding;
		var totalHeight = rowHeight;
		var totalWidth = rowWidth;

		// Load the ASCII characters.
		for (var current = 0; current < 256; current++) {
			/* The data parameter will contain the following information after a call to LoadBitmap:
				[0] : The distance from the cursor to the left side of the bitmap.
				[1] : The distance from the cursor to the top side of the bitmap.
				[2] : The number of rows in a bitmap.
				[3] : The number of pixels in each row of the bitmap.
				[4] : The distance to advance the cursor's X coordinate.
				[5] : The distance to advance the cursor's Y coordinate.

				LoadBitmap will also return a bitmap as a ByteBuffer so it can be drawn.
			*/
			this.SetSizeNative$quorum_integer(this.me_.GetSize());
			// Load character into FreeType
			var loadChar;
			if (sdf)
			{
			    // Load the character using a signed-distance field texture
			    loadChar = Module.cwrap('loadSDFCharC', 'number', ['string']);
			}
			else
			{
			    // Load the character normally
			    loadChar = Module.cwrap('loadCharC', 'number', ['string']);
			}

			var loadCharResult = loadChar(String.fromCharCode(current));
			if (loadCharResult == 1) {
				// error loading glyph
				console.log('Error loading glyph.');
			}

			// Create data array for glyph metrics (7 * 4 bytes = 28 bytes)
			var offset = Module._malloc(28);

			// Setup call to getBitmapData from WASM module
			var getBitmapData = Module.cwrap('getBitmapDataC', 'number', ['number']);

			// Pass array pointer to getBitmapData
			getBitmapData(offset);

			// Create array and copy glyph metrics into it
			currentData[0] = Module.getValue(offset, 'i32'); //glyph->bitmap_left;
			currentData[1] = Module.getValue(offset + 4, 'i32'); //glyph->bitmap_top;
			currentData[2] = Module.getValue(offset + 8, 'i32'); //glyph->bitmap.rows;
			currentData[3] = Module.getValue(offset + 12, 'i32'); //glyph->bitmap.width;
			currentData[4] = Module.getValue(offset + 16, 'i32'); //glyph->advance.x;
			currentData[5] = Module.getValue(offset + 20, 'i32'); //glyph->advance.y;
			currentData[6] = Module.getValue(offset + 24, 'i32'); //glyph->bitmap.pitch;

			// Free allocated memory
			Module._free(offset);

			// Calculate size of byte array for bitmap pixel buffer
			// size = |pitch|*rows
			var size = currentData[6];
			if (size < 0)
				size = -size;
			size *= currentData[2];

			// Allocate memory on Emscripten heap
			let num_bytes = size;
			let dataPtr = Module._malloc(num_bytes);
			let dataHeap = new Uint8Array(Module.HEAPU8.buffer, dataPtr, num_bytes);

			// Call WASM function
			var getBitmap = Module.cwrap('getBitmapC', null, ['number', 'number']);
			getBitmap(dataHeap.byteOffset, num_bytes);
			dataHeap = new Uint8Array(Module.HEAPU8.buffer, dataPtr, num_bytes);
			// Get data from Emscripten heap
			let value = new Uint8Array(dataHeap.buffer, dataHeap.byteOffset, num_bytes);

			var currentWidth = currentData[3];
			var currentHeight = currentData[2];

			if (currentWidth == 0 || currentHeight == 0) {
				// We use a single empty pixel to represent symbols that don't
				// have a visual representation, e.g. space or new line.
				currentWidth = 1;
				currentHeight = 1;
				var emptyPixel = new Uint8Array(1); // Initialized to zero
				pixels.push(emptyPixel.slice(0));
			}
			else {
				pixels.push(value.slice(0));
			}

			var glyph = new quorum_Libraries_Game_Graphics_Glyph_();
			glyph.Set_Libraries_Game_Graphics_Glyph__horizontalAdvance_(currentData[4] >> 6);
			glyph.Set_Libraries_Game_Graphics_Glyph__verticalAdvance_(currentData[5] >> 6);
			glyph.Set_Libraries_Game_Graphics_Glyph__lengthToGlyph_(currentData[0]);
			glyph.Set_Libraries_Game_Graphics_Glyph__heightFromBaseLine_(currentData[1]);
			glyphs[current] = glyph;

			table.Add$quorum_Libraries_Language_Object(glyph);

			var x = rowWidth;
			rowWidth += currentWidth + padding;

			if (rowWidth > maxSize) {
				var newRow = new ImageSheetRow(rowHeight, current - 1);
				rows.push(newRow);

				totalHeight += rowHeight;
				rowWidth = currentWidth;
				x = padding;
				rowHeight = padding;
			}
			
			if (rowWidth > totalWidth)
				totalWidth = rowWidth;

			if (currentHeight + padding > rowHeight) {
				rowHeight = currentHeight + padding;
				if (totalHeight + rowHeight > maxSize) {
					// We've exceeded the maximum size we can place in a Texture.
					// Return false to indicate failure.
					return false;
				}
			}

			regionData[current] = new TextureRegionData(x, totalHeight, currentWidth, currentHeight);

			// Free allocated memory
            Module._free(dataHeap.byteOffset);
		}

		totalHeight += rowHeight + padding;

		// Add the current and final row to the queue.
		rows.push(new ImageSheetRow(rowHeight, 255));

		// Assemble the ByteBuffers into a single ByteBuffer for use by PixelMap.
		var destination = new Uint8Array(totalWidth * totalHeight * 4);
		var currentRow = rows.shift(); // O(n)
		var currentSource = null;
		var currentRegion = null;
		var startOfRow = 0;
		var currentImage = 0;
		var destinationIndex = 0;

		for (var y = 0, subY = -padding; y < totalHeight; y++, subY++) {
			// The subY is the current row of pixels being rendered for the
			// current row of images. When it matches the height of the current
			// row of images, it's time to begin the next row.
			if (subY == currentRow.height) {
				startOfRow = currentRow.endOfRow + 1;

				if (rows.length > 0)
					currentRow = rows.shift(); // O(n)
				else
					currentRow = null;

				subY = -padding;
			}

			if (currentRow != null) {
				currentImage = startOfRow;
				currentSource = pixels[startOfRow];
				currentRegion = regionData[startOfRow];
			}

			for (var x = 0, subX = -padding; x < totalWidth; x++, subX++, destinationIndex += 4) {
                                destination[destinationIndex] = 255;
                                destination[destinationIndex + 1] = 255;
                                destination[destinationIndex + 2] = 255;
                            
				if (currentRow == null || currentImage > currentRow.endOfRow || subX < 0) {
                                        destination[destinationIndex + 3] = 0;
					continue;
				}

				// The subX is the current pixel x position being rendered in
				// the current image. When it matches the width of the current
				// image, it's time to begin the next one.
				if (subX >= currentRegion.width) {
					currentImage++;
					if (currentImage <= currentRow.endOfRow) {
						currentSource = pixels[currentImage];
						currentRegion = regionData[currentImage];
						subX = -padding;
					}
					else {
						continue;
					}
				}

				if (subY >= currentRegion.height || subY < 0 || subX < 0) {
					destination[destinationIndex + 3] = 0;
				}
				else {
					destination[destinationIndex + 3] = currentSource[currentRegion.width * subY + subX];
				}
			}
		}

		// Create Alpha pixel map
		var pixmap = new quorum_Libraries_Game_Graphics_PixelMap_();
		var map = pixmap.plugin_;
		var format = new quorum_Libraries_Game_Graphics_Format_();
		format.SetValue$quorum_integer(format.Get_Libraries_Game_Graphics_Format__RGBA8888_());
		map.LoadFromByteBuffer(destination, totalWidth, totalHeight, format);

		// Create texture
		var texture = new quorum_Libraries_Game_Graphics_Texture_();
		texture.LoadFromPixelMap$quorum_Libraries_Game_Graphics_PixelMap(pixmap);

		// Create color
		var c = new quorum_Libraries_Game_Graphics_Color_();
		c.SetColor$quorum_number$quorum_number$quorum_number$quorum_number(color.GetRed(), color.GetGreen(), color.GetBlue(), color.GetAlpha());
		texture.plugin_.fontColor = c;

		for (var i = 0; i < 256; i++) {
			var data = regionData[i];
			var glyph = glyphs[i];
			var region = new quorum_Libraries_Game_Graphics_TextureRegion_();
			region.LoadTextureRegion$quorum_Libraries_Game_Graphics_Texture$quorum_integer$quorum_integer$quorum_integer$quorum_integer(texture, data.x, data.y, data.width, data.height);

			glyph.texture = region;
		}

		// True indicates successful loading of the ImageSheet and caching of Glyph data.
		return true;
	};

	this.SystemGetHeight = function () {
		return this.GetLineHeight();
	};

	this.SystemGetMaximumAscent = function () {
		return this.GetMaximumAscent();
	};

	this.SystemGetMaximumDescent = function () {
		return this.GetMaximumDescent();
	};

	this.SystemGetUnderlinePosition = function () {
		var GetUnderlinePositionC = Module.cwrap('GetUnderlinePositionC', 'number', null);
		return (GetUnderlinePositionC() >> 6);
	};

	this.SystemGetUnderlineThickness = function () {
		var GetUnderlineThicknessC = Module.cwrap('GetUnderlineThicknessC', 'number', null);
		return (GetUnderlineThicknessC() >> 6);
	};

	this.GetLineHeight = function () {
		var GetLineHeightC = Module.cwrap('GetLineHeightC', 'number', null);
		return (GetLineHeightC() >> 6);
	};

	this.GetAvailableFonts = function () {
		// NYI
		return null;
	};

	this.GetMaximumAscent = function () {
		var GetMaximumAscentC = Module.cwrap('GetMaximumAscentC', 'number', null);
		return (GetMaximumAscentC() >> 6);
	};

	this.GetMaximumDescent = function () {
		var GetMaximumDescentC = Module.cwrap('GetMaximumDescentC', 'number', null);
		return (GetMaximumDescentC() >> 6);
	};

	this.GetLineGap = function () {
		// NYI
	};
}