#include <iostream>
#include <fstream>
#include <memory>
#include <nlohmann/json.hpp>
#include <opencv2/opencv.hpp>
#include <opencv2/freetype.hpp>

#include <chrono>

std::vector<std::string> split(const std::string &string, char delim) {
    std::stringstream sstream(string);
    std::vector<std::string> result;
    std::string item;
    while (std::getline(sstream, item, delim)) {
        result.push_back(item);
    }
    return result;
}

std::string get_filename_without_type(const std::string& path) {
    std::vector<std::string> file = split(path, '.');
    file.erase(file.end() - 1);
    std::string file_name;
    for (const std::string& part: file) {
        file_name += part;
    }
    return file_name;
}

int main(int argc, char** argv) {

    std::ifstream config_file("config.json");
    nlohmann::json config = nlohmann::json::parse( config_file);

    std::vector<std::string> palette = config["palette"];
    std::vector<int> font_size = config["font_size"];
    bool allow_txt_file = config["txt_file"];

    cv::Ptr<cv::freetype::FreeType2> freetype = cv::freetype::createFreeType2();
    freetype->loadFontData("resources/fonts/DejaVuSansMono.ttf", 0);

    if (argc != 2) {
        std::cout << "Usage: " << argv[0] << " <FilePath>" << std::endl;
        return -1;
    }

    cv::Mat content = cv::imread(argv[1], cv::IMREAD_COLOR);

    if (!content.data) {
        std::cout << "Could not open or find the image" << std::endl;
        return -1;
    }

    std::vector<cv::Mat> img_palette;
    for (const std::string& character: palette) {
        cv::Mat character_img(cv::Size(font_size[0],font_size[1]),CV_8UC3);
        character_img.setTo(cv::Scalar::all(0));
        freetype->putText(character_img, character,cv::Point(0,0),font_size[1],cv::Scalar(255,255,255),1,cv::LINE_AA,false);
        img_palette.push_back(character_img);
    }

    ///

    float ratio_width = std::max(static_cast<float>(font_size[0]) * static_cast<float>(config["ratio"]), 1.0f);
    float ratio_height = std::max(static_cast<float>(font_size[1]) * static_cast<float>(config["ratio"]), 1.0f);


    int cols_count = static_cast<int>(static_cast<float>(content.cols) / ratio_width) ;
    int rows_count = static_cast<int>(static_cast<float>(content.rows) / ratio_height) ;

    auto resized_content = cv::Mat(rows_count, cols_count, CV_8UC3);
    cv::resize(content, resized_content, cv::Size(cols_count, rows_count));


    cv::Mat output(
        cv::Size(
            resized_content.cols*font_size[0],
            resized_content.rows*font_size[1]),
        CV_8UC3);

    output.setTo(cv::Scalar::all(0));

    std::string new_filename(get_filename_without_type(argv[1])+'_'+std::to_string(output.cols)+'x'+std::to_string(output.rows)+'_'+"acsii");

    std::ofstream output_txt_file;

    if (allow_txt_file) {
        output_txt_file = std::ofstream(new_filename + ".txt");
    }

    int last_percent = -1;
    int percent;

    std::chrono::duration<double> elapsed_seconds{};
    std::chrono::high_resolution_clock::time_point start;
    std::chrono::high_resolution_clock::time_point end;


    for (int row = 0; row < rows_count; row++) {
        for (int col = 0; col < cols_count; col++) {
            auto pixel = resized_content.at<cv::Vec3b>(row, col);

            u_int index = std::min(static_cast<int>(round(static_cast<float>(pixel[0]+pixel[1]+pixel[2]) / 765.0f * static_cast<float>(palette.size()))),static_cast<int>(palette.size())-1);

            start = std::chrono::high_resolution_clock::now();

            cv::Point position(col*font_size[0],row*font_size[1]);
            cv::Rect2i sub_region_rect(position.x, position.y, font_size[0], font_size[1]);
            cv::Mat sub_region = output(sub_region_rect);
            img_palette.at(index).copyTo(sub_region);

            // freetype->putText(
            //     output,
            //     palette.at(index),
            //     cv::Point(
            //         col*font_size[0],
            //         row*font_size[1]),
            //     font_size[1],
            //     cv::Scalar::all(255),
            //     -1,
            //     cv::LINE_AA,
            //     false
            //     );

            end = std::chrono::high_resolution_clock::now();

            elapsed_seconds += end - start;

            if (allow_txt_file) {
                output_txt_file << palette.at(index);
            }
        }
        if (allow_txt_file) {
            output_txt_file << "\n";
        }

        percent = static_cast<int>((static_cast<float>(row) / static_cast<float>(rows_count)) * 100);
        if (percent > last_percent) {
            std::cout << "\r" << "Processing : " << percent << "%" << std::flush;
            last_percent = percent;
        }
    }

    if (!cv::imwrite(new_filename + ".png", output)) {
        std::cout << "Could save the file" << std::endl;
    }

    std::cout << std::endl << "File(s) saved at : " << "\t" << new_filename + ".png";

    if (allow_txt_file) {
        std::cout << "\t" << new_filename + ".txt";
    }

    std::cout << std::endl;

    std::cout << elapsed_seconds.count() << " seconds" << std::endl;

    return 0;
}