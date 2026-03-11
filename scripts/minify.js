#!/usr/bin/env bun
/**
 * Minify binary-client.js using Bun's built-in minifier
 * 
 * Usage: bun scripts/minify.js
 * 
 * This script:
 * 1. Reads public/js/binary-client.js
 * 2. Minifies using Bun's build API
 * 3. Writes to public/js/binary-client.min.js
 * 4. Reports size reduction
 */

import { build } from "bun";
import { statSync } from "fs";

const INPUT_FILE = "public/js/binary-client.js";
const OUTPUT_FILE = "public/js/binary-client.min.js";

async function minify() {
    console.log("🔧 Minifying binary-client.js with Bun...\n");
    
    // Get original file size
    const originalStats = statSync(INPUT_FILE);
    const originalSize = originalStats.size;
    console.log(`📄 Original: ${INPUT_FILE}`);
    console.log(`   Size: ${originalSize.toLocaleString()} bytes\n`);
    
    try {
        // Use Bun's build API with minification
        const result = await build({
            entrypoints: [INPUT_FILE],
            outdir: "public/js",
            naming: "binary-client.min.js",
            minify: {
                whitespace: true,
                identifiers: true,
                syntax: true,
            },
            target: "browser",
            format: "iife",
            sourcemap: "none",
        });
        
        if (!result.success) {
            console.error("❌ Minification failed:");
            for (const error of result.logs) {
                console.error(error);
            }
            process.exit(1);
        }
        
        // Get minified file size
        const minifiedStats = statSync(OUTPUT_FILE);
        const minifiedSize = minifiedStats.size;
        
        // Calculate reduction
        const reduction = originalSize - minifiedSize;
        const percentage = ((reduction / originalSize) * 100).toFixed(1);
        
        console.log(`✅ Minified: ${OUTPUT_FILE}`);
        console.log(`   Size: ${minifiedSize.toLocaleString()} bytes\n`);
        
        console.log("📊 Results:");
        console.log(`   Original:  ${originalSize.toLocaleString()} bytes`);
        console.log(`   Minified:  ${minifiedSize.toLocaleString()} bytes`);
        console.log(`   Reduction: ${reduction.toLocaleString()} bytes (${percentage}%)\n`);
        
        console.log("✨ Done!");
        
    } catch (error) {
        console.error("❌ Error during minification:", error);
        process.exit(1);
    }
}

minify();