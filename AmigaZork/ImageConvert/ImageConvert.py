import sys

if __name__ == '__main__':
    fileIn = open(sys.argv[1], "rb")
    inBytes = fileIn.read()
    fileIn.close()

    bitplanesSize = int((320*180*6)/8)

    fileOut = open(sys.argv[2], "wb")
    # Write the palette first
    fileOut.write(inBytes[bitplanesSize:])

    # Write chunky pixels
    for y in range(180):
        for x in range(320):
            thePixel = 0
            for plane in range(6):
                thePixel = thePixel << 1
                planeY = int((y * 320 * 6)/8)
                planePixel = inBytes[planeY + int(x/8) + (plane * int(320/8))]
                planePixel = planePixel >> (7-(x & 7))
                planePixel = planePixel & 1
                thePixel = thePixel | planePixel
            fileOut.write(bytes([thePixel]))
    fileOut.close()
