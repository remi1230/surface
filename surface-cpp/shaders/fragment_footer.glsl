// Généré par tools/extract_web_data.mjs depuis js/shaders-frags.js — ne pas éditer à la main.

    // __FOOTER_START__
    //Checkerboard
    if(U < 2.0 && length(col) > U){ discard; }

    // Color inversion when INV button is active
	col = mix(col, vec3(1.0)-col, invcol);

    // Hue rotation (degrees, cycle 0..360) via YIQ luma-chroma matrix
    col = hueRotateYIQ(col, radians(colorRotation));

    col = (col - 0.5) * colorContrast + 0.5;

	// Lighting when the lamp button is active
	if(islight == 1.0){
		col*= (light(lampPosition, col) + light(-lampPosition, col));
		col = col / (col + vec3(1.0));
		col = pow(col, vec3(1.0 / 2.2));
	}

	fragColor = vec4(col, 1.0);
}
