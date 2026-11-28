# Red-Julia-Set-Fractal-Generator
This program generates an image file juliaset.bmp based on input parameters.

Usage ./redjulia.bin creal cimag xstart xend ystart height width

e.g. ./redjulia.bin .33 .4 -2.1 2.1 -1.2 900 1600

e.g. ./redjulia.bin .33 .4 -.3 .4 -1 900 1600


creal and cimag are the real and imaginary components used in the z^2 + c equation use to generate Julia set fractals.

xstart and xend are the real horizontal limits of the image to be produced.

ystart is the imaginary limit at the bottom of the image to be produced. yend is calculated internally from the aspect ratio.

height and width are the vertical and horizontal pixel lengths of the image to be produced.

NEW!
====

For a simple browser based form with image navigation and zoom, use qwen3827bredjuliaform.* with PHP, Apache, ffmpeg installed and the whitelisted commands service here - https://github.com/FastAsChuff/Whitelisted-Shell-Commands-Via-Socket

Run the service as www-data from /var/www/ where the tcpwhitelist and qwen3827btcpwhitelist2.bin files need to be.

Make a directory /var/www/html/julia/ for the qwen3827bredjuliaform.* files.

Make a directory /var/www/julia/ for the copyjulia.sh and redjulia.bin files.

Make both these directories read/writable by www-data.

Visit at localhost/julia/qwen3827bredjuliaform.php in the browser.
