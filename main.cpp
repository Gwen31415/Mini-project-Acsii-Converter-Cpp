#include <iostream>
#include <fstream>
#include <memory>
#include <nlohmann/json.hpp>
#include <opencv2/opencv.hpp>
#include <opencv2/freetype.hpp>

#include <chrono>

static std::ifstream config_file;
static nlohmann::json config;

static std::vector colors({
    cv::Scalar(1,1,1),
    cv::Scalar(1,0,0),
    cv::Scalar(0,1,0),
    cv::Scalar(0,0,1),
    cv::Scalar(0,1,1),
    cv::Scalar(1,0,1),
    cv::Scalar(1,1,0),
});
static std::vector<std::string> palette;
static std::vector<int> font_size;
static int font_height ;
static bool allow_txt_file;
static float ratio;
static double color_bias;

static cv::Ptr<cv::freetype::FreeType2> freetype;

static std::vector<std::vector<cv::Mat>> img_palette(colors.size());


static std::vector<std::string> split(const std::string &string, const char delim) {
    std::stringstream sstream(string);
    std::vector<std::string> result;
    std::string item;
    while (std::getline(sstream, item, delim)) {
        result.push_back(item);
    }
    return result;
}

static std::string get_filename_without_type(const std::string& path) {
    std::vector<std::string> file = split(path, '.');
    file.erase(file.end() - 1);
    std::string file_name;
    for (const std::string& part: file) {
        file_name += part;
    }
    return file_name;
}

static cv::Mat convert(const cv::Mat &input, bool log, const std::optional<std::string> &file_path) {


    cv::Mat output(
        cv::Size(
            input.cols*font_size[0],
            input.rows*font_size[1]),
        CV_8UC3);

    output.setTo(cv::Scalar::all(0));

    std::ofstream output_txt_file;

    bool allow_txt_output = file_path.has_value();

    if (allow_txt_output) {
        output_txt_file = std::ofstream(*file_path + ".txt");
    }

    int last_percent = -1;

    for (int row = 0; row < input.rows; row++) {
        for (int col = 0; col < input.cols; col++) {
            const auto &pixel = input.at<cv::Vec3b>(row, col);

            const u_int index = std::min(static_cast<int>(round(static_cast<float>(pixel[0]+pixel[1]+pixel[2]) / 765.0f * static_cast<float>(palette.size()))),static_cast<int>(palette.size())-1);

            const cv::Point position(col*font_size[0],row*font_size[1]);
            cv::Rect2i sub_region_rect(position.x, position.y, font_size[0], font_size[1]);
            cv::Mat sub_region = output(sub_region_rect);
            if (color_bias == 0) {
                img_palette.at(0).at(index).copyTo(sub_region);
            } else {

                double max_value = std::max({pixel[0], pixel[1],pixel[2]});
                cv::Scalar normalized_color = pixel / max_value;

                std::vector<double> dist(colors.size() - 1);

                for (int i = 1; i < colors.size(); i++) {

                    cv::Scalar dist_scalar;
                    cv::absdiff(normalized_color, colors[i], dist_scalar);
                    dist[i-1] = dist_scalar[0] + dist_scalar[1] + dist_scalar[2];
                }

                auto min_it = std::ranges::min_element(dist);
                double closest_dist = *min_it;
                int closest_dist_index = std::distance(dist.begin(), min_it);

                if (closest_dist < color_bias) {
                    img_palette.at(closest_dist_index+1).at(index).copyTo(sub_region);
                } else {
                    img_palette.at(0).at(index).copyTo(sub_region);
                }
            }

            if (allow_txt_output) {
                output_txt_file << palette.at(index);
            }
        }
        if (allow_txt_output) {
            output_txt_file << "\n";
        }

        if (log) {
            if (const int percent = static_cast<int>((static_cast<float>(row) / static_cast<float>(input.rows)) * 100); percent > last_percent) {
                std::cout << "\r" << "Processing : " << percent << "%" << std::flush;
                last_percent = percent;
            }
        }
    }
    return output;
}

static bool convert_image(const char image_filename[]) {
    const cv::Mat content = cv::imread(image_filename, cv::IMREAD_COLOR);

    if (!content.data) {
        return false;
    }

    std::cout << std::endl << "File loaded as an image" << std::endl;

    const float ratio_width = std::max(static_cast<float>(font_size[0]) * ratio, 1.0f);
    const float ratio_height = std::max(static_cast<float>(font_size[1]) * ratio, 1.0f);

    const int cols_count = static_cast<int>(static_cast<float>(content.cols) / ratio_width) ;
    const int rows_count = static_cast<int>(static_cast<float>(content.rows) / ratio_height) ;

    auto resized_content = cv::Mat(rows_count, cols_count, CV_8UC3);
    cv::resize(content, resized_content, cv::Size(cols_count, rows_count));

    std::string new_filename(
        get_filename_without_type(image_filename) + '_' + std::to_string(cols_count * font_size[0]) + 'x' + std::to_string(rows_count * font_size[1]) + '_' + "acsii");

    cv::Mat output;

    if (allow_txt_file) {
        output = convert(resized_content,true,new_filename);
    } else {
        output = convert(resized_content, true, std::nullopt);
    }



    if (!cv::imwrite(new_filename + ".png", output)) {
        std::cout << "Could save the file" << std::endl;
    }

    std::cout << std::endl << "File(s) saved at : " << "\t" << new_filename + ".png";

    if (allow_txt_file) {
        std::cout << "\t" << new_filename + ".txt";
    }

    return true;
}


static bool convert_video(const char video_filename[]) {

    cv::VideoCapture inputVideo(video_filename);

    if (!inputVideo.isOpened()) {
        return false;
    }

    std::cout << std::endl << "File loaded as a video" << std::endl;

    const float ratio_width = std::max(static_cast<float>(font_size[0]) * ratio, 1.0f);
    const float ratio_height = std::max(static_cast<float>(font_size[1]) * ratio, 1.0f);

    const int cols_count = static_cast<int>(static_cast<float>(inputVideo.get(cv::CAP_PROP_FRAME_WIDTH)) / ratio_width) ;
    const int rows_count = static_cast<int>(static_cast<float>(inputVideo.get(cv::CAP_PROP_FRAME_HEIGHT)) / ratio_height) ;

    std::string new_filename;

    cv::VideoWriter outputVideo;

    cv::Mat frame;
    cv::Mat resized_frame(rows_count, cols_count, CV_8UC3);

    cv::Size frame_size;
    int frame_counter = 0;
    const auto frame_count = static_cast<float>(inputVideo.get(cv::CAP_PROP_FRAME_COUNT));
    int last_percent = -1;

    while (inputVideo.read(frame)) {

        cv::resize(frame, resized_frame, cv::Size(cols_count, rows_count));

        if (frame_size.empty()) {
            const cv::Mat current_frame = convert(resized_frame, false, std::nullopt);
            frame_size = cv::Size(current_frame.cols, current_frame.rows);
            new_filename = get_filename_without_type(video_filename) + "_" + std::to_string(frame_size.width) + "x" + std::to_string(frame_size.height) + "_acsii.mp4";
            outputVideo.open(
                new_filename,
                cv::VideoWriter::fourcc('a', 'v', 'c', '1'),
                inputVideo.get(cv::CAP_PROP_FPS),
                frame_size
                );
            if (!outputVideo.isOpened()) {
                std::cout << "Could not open output video for writing" << std::endl;
                return false;
            }
            outputVideo.write(current_frame);
            continue;
        }
        frame_counter += 1;

        outputVideo.write(convert(resized_frame, false, std::nullopt));

        if (const int percent = static_cast<int>((static_cast<float>(frame_counter) / frame_count) * 100); percent > last_percent) {
            std::cout << "\r" << "Processing : " << percent << "%" << std::flush;
            last_percent = percent;
        }

    }

    outputVideo.release();

    std::cout << std::endl << "File(s) saved at : " << "\t" << new_filename;

    return true;
}

static void convert_stream(const int device_index = 0) {

    cv::VideoCapture inputStream(device_index);

    if (!inputStream.isOpened()) {
        std::cout << "Camera index out of range" << std::endl;
        return;
    }

    std::cout << std::endl << "Stream Loaded" << std::endl;

    const float ratio_width = std::max(static_cast<float>(font_size[0]) * ratio, 1.0f);
    const float ratio_height = std::max(static_cast<float>(font_size[1]) * ratio, 1.0f);

    const int cols_count = static_cast<int>(static_cast<float>(inputStream.get(cv::CAP_PROP_FRAME_WIDTH)) / ratio_width) ;
    const int rows_count = static_cast<int>(static_cast<float>(inputStream.get(cv::CAP_PROP_FRAME_HEIGHT)) / ratio_height) ;



    cv::namedWindow("Test", cv::WINDOW_NORMAL);

    cv::Mat frame;
    cv::Mat resized_frame(rows_count, cols_count, CV_8UC3);

    cv::Size frame_size;

    while (true) {

        std::cout << 1 << std::endl;

        inputStream >> frame;

        cv::resize(frame, resized_frame, cv::Size(cols_count, rows_count));


        if (frame_size.empty()) {
            const cv::Mat current_frame = convert(resized_frame, false, std::nullopt);
            frame_size = cv::Size(current_frame.cols, current_frame.rows);
            // outputVideo.open(
            //     new_filename,
            //     cv::VideoWriter::fourcc('a', 'v', 'c', '1'),
            //     inputVideo.get(cv::CAP_PROP_FPS),
            //     frame_size
            //     );
            // if (!outputVideo.isOpened()) {
            //     std::cout << "Could not open output video for writing" << std::endl;
            //     return false;
            // }
            // outputVideo.write(current_frame);
            cv::imshow(
            "Test",
            current_frame
            );
            continue;
        }

        if (frame.empty()) {
            break;
        }

        cv::imshow(
            "Test",
            convert(resized_frame, false, std::nullopt)
            );

        if (cv::waitKey(1) == 27) {
            std::cout << std::endl << "Exiting..." << std::endl;
            break;
        }
    }

    std::cout << "Stream ended" << std::endl;

    inputStream.release();
    cv::destroyAllWindows();

}

int main(const int argc, char** argv) {

    if (argc != 2) {
        std::cout << "Usage: " << argv[0] << " <FilePath>" << std::endl;
        return -1;
    }

    std::chrono::duration<double> elapsed_seconds{};

    const std::chrono::high_resolution_clock::time_point start = std::chrono::high_resolution_clock::now();

    config_file = std::ifstream("config.json");
    config = nlohmann::json::parse( config_file);

    palette = config["palette"];
    font_size = static_cast<std::vector<int>>(config["font_size"]);
    font_height = config["font_height"];
    allow_txt_file = config["txt_file"];
    ratio = config["ratio"];
    color_bias = config["color_bias"];

    freetype = cv::freetype::createFreeType2();
    freetype->loadFontData("resources/fonts/DejaVuSansMono.ttf", 0);

    for (const std::string& character: palette) {
        cv::Mat character_img(cv::Size(font_size[0],font_size[1]),CV_8UC3);
        character_img.setTo(cv::Scalar::all(0));
        freetype->putText(character_img, character,cv::Point(0,0),font_height,cv::Scalar(255,255,255),1,cv::LINE_AA,false);
        for (int i=0; i<colors.size(); i++) {
            cv::Mat result;
            cv::multiply(character_img, colors[i], result);
            img_palette.at(i).push_back(result);
        }
    }

    const std::string file_path = argv[1];

    if (47<*argv[1] && *argv[1]<58) {
        int cam_index;
        std::from_chars(argv[1],argv[1] + std::strlen(argv[1]),cam_index,10);
        convert_stream(cam_index);
    } else if (convert_image(argv[1])) {}
    else if (convert_video(argv[1])) {}
    else {std::cout << "Couldn't handle " << file_path << std::endl;}

    std::cout << std::endl;

    const std::chrono::high_resolution_clock::time_point end = std::chrono::high_resolution_clock::now();

    elapsed_seconds += end - start;

    std::cout << "Process ended in : " << elapsed_seconds.count() << " seconds" << std::endl;

    return 0;
}
