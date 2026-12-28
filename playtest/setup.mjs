import { readFile, copyFile, constants } from "node:fs/promises";
import { resolve } from "node:path";
import { randomBytes } from "node:crypto";
import { parseEnv } from "node:util";
import { root } from "./config.mjs";
import { atomicWrite } from "./report.mjs";

async function readEnvFile(file) {
  return readFile(file, "utf8").catch((error) => {
    if (error.code === "ENOENT") return "";
    throw error;
  });
}

async function main() {
  const envFile = resolve(root, ".env");
  let original = await readEnvFile(envFile);
  const env = parseEnv(original);
  for (const name of ["PLAYTEST_TOKEN"]) {
    if (!env[name]) {
      const value = randomBytes(32).toString("hex");
      original += "\n" + name + "=" + value + "\n";
      env[name] = value;
    }
    if (env[name].length < 24)
      throw new Error(
        name + " must contain at least 24 characters; update .env",
      );
  }
  if (original !== (await readEnvFile(envFile)))
    await atomicWrite(envFile, original);

  const settingsPath = resolve(root, "playtest/config.json");
  try {
    await copyFile(
      resolve(root, "playtest/config.example.json"),
      settingsPath,
      constants.COPYFILE_EXCL,
    );
  } catch (error) {
    if (error.code !== "EEXIST") throw error;
  }

  console.log("Ready. Edit playtest/config.json and run npm start.");
}
await main();
