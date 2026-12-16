shader_type canvas_item;
render_mode unshaded, blend_disabled;

uniform vec3 sun = vec3(0.0, 0.0, 1.0);
uniform float solar_beam = 1361.0;
uniform bool vegetation_on = true;
uniform bool night_shading = true;
uniform float region_side = 32.0;
uniform int map_mode = 0;
uniform float chunk_side = 32.0;
varying vec2 world_cell;

const vec3 MATERIALS[10] = {
	vec3(0.55, 0.51, 0.48), // rocha
	vec3(0.73, 0.60, 0.61), // granito
	vec3(0.35, 0.39, 0.44), // basalto
	vec3(0.84, 0.79, 0.66), // calcário
	vec3(0.76, 0.51, 0.35), // arenito
	vec3(0.69, 0.41, 0.36), // argila
	vec3(0.66, 0.60, 0.52), // cascalho
	vec3(0.91, 0.77, 0.54), // areia
	vec3(0.57, 0.44, 0.35), // sedimentos
	vec3(0.65, 0.53, 0.41)  // solo mineral
};

void vertex() {
	world_cell = (MODEL_MATRIX * vec4(VERTEX, 0.0, 1.0)).xy;
}

vec3 water_color(float depth, float kind) {
	vec3 shallow = kind > 2.5 ? vec3(0.29, 0.68, 0.77) : vec3(0.40, 0.74, 0.77);
	vec3 deep = vec3(0.065, 0.22, 0.37);
	return mix(shallow, deep, smoothstep(0.00, 0.90, depth));
}

vec3 altitude_color(float value) {
	if (value < 0.5) {
		return mix(vec3(0.12, 0.23, 0.40), vec3(0.37, 0.65, 0.73), value * 2.0);
	}
	float land = (value - 0.5) * 2.0;
	vec3 low = mix(vec3(0.69, 0.53, 0.35), vec3(0.63, 0.36, 0.28), smoothstep(0.0, 0.6, land));
	return mix(low, vec3(0.99, 0.94, 0.82), smoothstep(0.42, 0.98, land));
}

void fragment() {
	vec4 input_data = texture(TEXTURE, UV);
	int material_id = clamp(int(round(input_data.r * 255.0)), 0, 9);
	float water = round(input_data.g * 255.0);
	vec3 color;
	if ((map_mode == 0 && vegetation_on) || map_mode == 55) {
		color = input_data.rgb;
	} else if (map_mode == 30 || map_mode == 33 || map_mode == 43) {
		vec2 p = fract(world_cell / region_side) - 0.5;
		vec2 d = input_data.rg * 2.0 - 1.0;
		color = mix(vec3(.06,.11,.15), vec3(.1,.72,.72), input_data.b);
		float x = dot(p,d);
		float y = abs(dot(p,vec2(-d.y,d.x)));
		bool arrow = (x > -.32 && x < .18 && y < .045) || (x >= .08 && x < .38 && y < (.38-x)*.65);
		if (arrow && input_data.b > 0.0) color = vec3(1.0,.91,.62);
	} else if (map_mode >= 20 && map_mode <= 22) {
		vec3 normal = normalize(vec3((input_data.rg * 255.0 - 128.0) / 127.5, input_data.b));
		float incident = solar_beam * max(0.0, dot(normal, sun));
		float amount = (map_mode == 21 ? incident * (1.0 - input_data.a) : incident) / 1361.0;
		if (map_mode == 22) {
			color = mix(vec3(0.07, 0.18, 0.27), vec3(0.94, 0.98, 0.99), clamp(input_data.a / 0.5, 0.0, 1.0));
		} else {
			color = mix(vec3(0.065, 0.085, 0.19), vec3(0.72, 0.23, 0.24), smoothstep(0.0, 0.58, amount));
			color = mix(color, vec3(1.0, 0.82, 0.36), smoothstep(0.48, 0.92, amount));
			color = mix(color, vec3(1.0, 0.985, 0.86), smoothstep(0.9, 1.0, amount));
		}
	} else if (map_mode >= 15) {
		color = input_data.rgb;
	} else if (map_mode == 1) {
		color = altitude_color(input_data.r);
	} else if (map_mode == 2) {
		color = mix(vec3(0.11, 0.13, 0.20), vec3(1.0, 0.76, 0.45), sqrt(input_data.r));
	} else if (map_mode == 3) {
		color = mix(vec3(0.18, 0.43, 0.62), vec3(0.92, 0.63, 0.35), input_data.r);
	} else if (map_mode == 4) {
		color = mix(vec3(0.13, 0.14, 0.20), vec3(0.99, 0.56, 0.35), sqrt(input_data.r));
	} else if (map_mode == 5 || map_mode == 6) {
		color = MATERIALS[material_id];
	} else if (map_mode == 7) {
		color = water > 0.5 ? water_color(input_data.r, water) : vec3(0.26, 0.23, 0.21);
	} else if (map_mode == 8) {
		float flow = smoothstep(0.18, 0.64, input_data.r);
		color = mix(vec3(0.16, 0.14, 0.18), vec3(0.91, 0.56, 0.28), flow);
		if (water > 0.5) {
			color = water > 2.5 ? vec3(0.32, 0.79, 0.90) : vec3(0.19, 0.43, 0.62);
		}
	} else if (map_mode == 10) {
		color = mix(vec3(0.16, 0.19, 0.22), vec3(0.95, 0.71, 0.40), sqrt(input_data.r));
	} else if (map_mode == 11) {
		color = mix(vec3(0.15, 0.28, 0.42), vec3(0.96, 0.81, 0.61), input_data.r);
	} else if (map_mode == 12) {
		color = mix(vec3(0.17, 0.15, 0.26), vec3(0.81, 0.71, 0.98), input_data.r);
	} else if (map_mode == 13) {
		color = mix(vec3(0.21, 0.25, 0.34), vec3(0.99, 0.69, 0.41), input_data.r);
	} else if (map_mode == 14) {
		color = water > 0.5 ? water_color(input_data.r, water) : vec3(0.26, 0.23, 0.21);
	} else if (water > 0.5) {
		color = water_color(input_data.b, water);
	} else {
		vec2 sub = floor(fract(world_cell) * 4.0);
		float grain = fract(input_data.b * 3.17 + sub.x * 0.157 + sub.y * 0.307);
		float detail = 1.0 - smoothstep(0.13, 0.42, max(fwidth(world_cell.x), fwidth(world_cell.y)));
		float tone = 0.78 + input_data.a * 0.36 + (input_data.b - 0.5) * 0.085
			+ (grain - 0.5) * detail * 0.10;
		color = MATERIALS[material_id] * tone;
	}
	if (map_mode == 9) {
		vec2 offset = mod(world_cell, chunk_side);
		vec2 line = min(offset, vec2(chunk_side) - offset);
		vec2 screen = line / max(fwidth(world_cell), vec2(0.0001));
		float border = 1.0 - smoothstep(0.15, 0.95, min(screen.x, screen.y));
		color = mix(color, vec3(1.0, 0.90, 0.65), border * 0.55);
	}
	if (map_mode == 0 && night_shading) {
		float day = smoothstep(-0.12, 0.32, sun.z);
		vec3 night = color * vec3(0.24, 0.34, 0.53) + vec3(0.012, 0.023, 0.054);
		color = mix(night, color, day);
		color *= mix(vec3(1.0), vec3(1.19, 0.91, 0.72), 4.0 * day * (1.0 - day));
	}
	COLOR = vec4(color, 1.0);
}
