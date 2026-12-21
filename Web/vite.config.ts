import {defineConfig} from 'vite';
export default defineConfig({envDir:false,base:'./',build:{sourcemap:false,rollupOptions:{output:{manualChunks:{three:['three']}}}}});
